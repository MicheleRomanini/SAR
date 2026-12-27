/*
ESP32_KISS_TNC_1200.ino  --  Arduino ESP32 core 3.x / IDF 5.x edition
====================================================================
1200 baud packet TNC (Bell 202 AFSK, AX.25 HDLC), KISS on:
  Bluetooth Classic SPP (APRSdroid), BLE (Mobilinkd profile, WoAD),
  USB serial 115200 (Direwolf SERIALKISS, YAAC...).

Radio wiring unchanged:
  GPIO25 DAC1 -> 100n -> 10k pot -> MIC      GPIO35 <- 100n <- 1k <- SPK
  GPIO27 -> 330R -> PC817 -> PTT             GPIO2 -> DCD LED

Changes vs 2.x version (HAL only, modem core identical):
  - TX: new timer API  timerBegin(Hz) / timerAttachInterrupt(2-arg) / timerAlarm()
  - TX: dacWrite() only (core 3.x oneshot driver); legacy dac driver removed
  - RX: adc_continuous driver @ 38400 Hz, decimated 4:1 -> 9600 Hz demod
        (replaces legacy i2s+adc; built-in ADC DMA has no i2s_std equivalent)
  - BLE: getData()/getLength(), MTU-aware notification chunking

Build: Arduino IDE, "ESP32 Dev Module", arduino-esp32 core 3.x,
       Partition Scheme: "Huge APP (3MB No OTA/1MB SPIFFS)".
Do NOT call analogRead() anywhere (conflicts with adc_continuous).
License: MIT. Amateur frequencies only, valid license required.
*/

/* ================= USER CONFIG ================= */
#define BT_DEVICE_NAME   "ESP32-TNC"
#define PIN_TX_DAC       25
#define PIN_RX_ADC_CH    ADC_CHANNEL_7   // GPIO35 (ADC1_CH7, input-only)
#define PIN_PTT          27
#define PIN_LED_DCD       2
#define ENABLE_BT_CLASSIC  1
#define ENABLE_BT_BLE      1
#define ENABLE_USB_KISS    1
#define BOOT_BANNER        1
#define USB_BAUD        115200
#define TXDELAY_DEFAULT_MS 300
#define TXTAIL_FLAGS       3
#define PERSIST_DEFAULT    63
#define SLOTTIME_DEFAULT_MS 100
#define TX_WATCHDOG_MS   10000
#define TX_AMP             100
/* ============ END OF USER CONFIG ============ */

#ifndef HOST_TEST
#include <Arduino.h>
#include "esp_adc/adc_continuous.h"
#include "soc/soc_caps.h"
#if ENABLE_BT_CLASSIC
#include <BluetoothSerial.h>
#endif
#if ENABLE_BT_BLE
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#endif
#define FN_IRAM  IRAM_ATTR
#define MEM_DRAM DRAM_ATTR
#else
#define FN_IRAM
#define MEM_DRAM
#endif

#include <stdint.h>
#include <string.h>
#include <stdbool.h>

/* ================= MODEM CONSTANTS ================= */
#define RX_RATE          9600          // demod rate (8 samples/bit)
#define ADC_RATE        38400          // adc_continuous rate; /4 -> RX_RATE
                                       // (must be >= 20 kHz on ESP32)
#define TX_RATE         26400          // DAC tick (22 samples/bit)
#define TX_SPB             22
#define DDS_MARK         2979          // ~1200 Hz
#define DDS_SPACE        5461          // ~2200 Hz
#define BAUD             1200
#define MAX_FRAME         340
#define TXQ_LEN             8
#define BLE_RXQ          4096
#define DCD_THRESHOLD 20000000000LL

static const int8_t MEM_DRAM SINE64[64] = {
0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 126,
127, 126, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-126,
-127,-126,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12
};

static const int16_t MEM_DRAM COS_M[8] = { 256, 181,   0,-181,-256,-181,   0, 181 };
static const int16_t MEM_DRAM SIN_M[8] = {   0, 181, 256, 181,   0,-181,-256,-181 };
static const int16_t MEM_DRAM COS_S[8] = { 256,  33,-247, -98, 222, 156,-181,-203 };
static const int16_t MEM_DRAM SIN_S[8] = {   0, 254,  66,-237,-128, 203, 181,-156 };

/* ================= AX.25 FCS ================= */
static FN_IRAM uint16_t fcs_update(uint16_t fcs, uint8_t b) {
  fcs ^= b;
  for (int i = 0; i < 8; i++)
    fcs = (fcs & 1) ? (fcs >> 1) ^ 0x8408 : (fcs >> 1);
  return fcs;
}

/* ================= KISS ================= */
#define KISS_FEND   0xC0
#define KISS_FESC   0xDB
#define KISS_TFEND  0xDC
#define KISS_TFESC  0xDD
#define KISS_HOST_USB     0
#define KISS_HOST_CLASSIC 1
#define KISS_HOST_BLE     2

static uint16_t cfg_txdelay_ms   = TXDELAY_DEFAULT_MS;
static uint8_t  cfg_persist      = PERSIST_DEFAULT;
static uint16_t cfg_slottime_ms  = SLOTTIME_DEFAULT_MS;
static bool     cfg_fullduplex   = false;

extern void hal_host_write(uint8_t b);

struct KissHostParser {
  uint8_t buf[MAX_FRAME + 1];  // KISS command byte plus AX.25 frame
  uint16_t len = 0;
  bool escaped = false;
  bool in_frame = false;
  bool discard_frame = false;
  uint8_t pending_frame[MAX_FRAME];
  uint16_t pending_len = 0;
  bool pending = false;
};

static KissHostParser usb_kiss_parser;
static KissHostParser classic_kiss_parser;
static KissHostParser ble_kiss_parser;
static volatile uint32_t stat_kiss_input_drops = 0;
static volatile uint32_t stat_kiss_queue_backpressure = 0;
static uint8_t pending_service_next = 0;

static void kiss_send_frame(const uint8_t *d, uint16_t n) {
  hal_host_write(KISS_FEND);
  hal_host_write(0x00);
  for (uint16_t i = 0; i < n; i++) {
    uint8_t b = d[i];
    if (b == KISS_FEND)      { hal_host_write(KISS_FESC); hal_host_write(KISS_TFEND); }
    else if (b == KISS_FESC) { hal_host_write(KISS_FESC); hal_host_write(KISS_TFESC); }
    else hal_host_write(b);
  }
  hal_host_write(KISS_FEND);
}

/* ================= TX PATH ================= */
static uint8_t  txq_buf[TXQ_LEN][MAX_FRAME];
static uint16_t txq_len[TXQ_LEN];
static uint8_t txq_head = 0, txq_tail = 0, txq_count = 0;
volatile bool tx_active = false;
volatile bool ptt_on    = false;
static uint8_t  tx_frame[MAX_FRAME + 2];
static uint16_t tx_frame_len;
static uint16_t tx_byte_idx;
static uint8_t  tx_cur_byte;
static uint8_t  tx_bit_idx;
static uint8_t  tx_ones;
static bool     tx_stuff;
static uint16_t tx_pre_flags;
static uint8_t  tx_tail_flags;
static uint8_t  tx_phase;          /* 0=preamble 1=data 2=tail 3=done */
static uint8_t  tx_tone;           /* NRZI: 1=mark 0=space */
static uint16_t dds_acc;
static uint8_t  tx_spb_cnt;

static uint16_t txdelay_flags(void) {
  uint32_t f = (uint32_t)cfg_txdelay_ms * 3 / 20;
  return f < 4 ? 4 : (uint16_t)f;
}

static bool tnc_tx_enqueue(const uint8_t *frame, uint16_t len) {
  if (len == 0 || len > MAX_FRAME || txq_count >= TXQ_LEN) return false;
  memcpy(txq_buf[txq_head], frame, len);
  txq_len[txq_head] = len;
  txq_head = (txq_head + 1) % TXQ_LEN;
  txq_count++;
  return true;
}

static bool tnc_tx_begin(void) {
  if (tx_active || txq_count == 0) return false;
  tx_frame_len = txq_len[txq_tail];
  memcpy(tx_frame, txq_buf[txq_tail], tx_frame_len);
  txq_tail = (txq_tail + 1) % TXQ_LEN;
  txq_count--;
  uint16_t f = 0xFFFF;
  for (uint16_t i = 0; i < tx_frame_len; i++) f = fcs_update(f, tx_frame[i]);
  f ^= 0xFFFF;
  tx_frame[tx_frame_len++] = f & 0xFF;
  tx_frame[tx_frame_len++] = f >> 8;
  tx_phase = 0;
  tx_pre_flags  = txdelay_flags();
  tx_tail_flags = TXTAIL_FLAGS;
  tx_bit_idx = 0; tx_ones = 0; tx_stuff = false;
  tx_byte_idx = 0; tx_cur_byte = tx_frame[0];
  tx_tone = 1; dds_acc = 0; tx_spb_cnt = 0;
  ptt_on = true;
  tx_active = true;
  return true;
}

static void tnc_tx_abort(void) {
  tx_active = false;
  ptt_on = false;
}

static FN_IRAM uint8_t tx_next_bit(void) {
  if (tx_phase == 0 || tx_phase == 2) {              /* flags */
    uint8_t b = (0x7E >> tx_bit_idx) & 1;
    if (++tx_bit_idx == 8) {
      tx_bit_idx = 0;
      if (tx_phase == 0) { if (--tx_pre_flags == 0) tx_phase = 1; }
      else               { if (--tx_tail_flags == 0) tx_phase = 3; }
    }
    return b;
  }
  if (tx_stuff) { tx_stuff = false; tx_ones = 0; return 0; }
  uint8_t b = (tx_cur_byte >> tx_bit_idx) & 1;
  if (b) { if (++tx_ones == 5) tx_stuff = true; } else tx_ones = 0;
  if (++tx_bit_idx == 8) {
    tx_bit_idx = 0;
    if (++tx_byte_idx >= tx_frame_len) tx_phase = 2;
    else tx_cur_byte = tx_frame[tx_byte_idx];
  }
  return b;
}

static FN_IRAM uint8_t modem_tx_sample(void) {
  if (!tx_active) return 128;
  dds_acc += tx_tone ? DDS_MARK : DDS_SPACE;
  int16_t s = SINE64[dds_acc >> 10];
  if (++tx_spb_cnt >= TX_SPB) {
    tx_spb_cnt = 0;
    uint8_t bit = tx_next_bit();
    if (tx_phase == 3) { tx_active = false; ptt_on = false; }
    else if (bit == 0) tx_tone ^= 1;                 /* NRZI */
  }
  return 128 + ((s * TX_AMP) >> 7);
}

/* ================= RX PATH (unchanged) ================= */
static int16_t  rx_win[8];
static uint8_t  rx_pos = 0;
static int32_t  rx_dc = 0;
static uint8_t  dpll_phase = 0, since_trans = 99;
static uint8_t  last_level = 0, last_bit_level = 0;
static uint8_t  rx_ones = 0, rx_nbits = 0, rx_cur = 0;
static uint8_t  rx_frame[MAX_FRAME + 4];
static uint16_t rx_flen = 0;
static bool     rx_in_frame = false;
static int64_t  dcd_avg = 0;
volatile bool dcd = false;
volatile uint32_t stat_rx_frames = 0, stat_rx_errors = 0, stat_tx_frames = 0;

static void hdlc_rx_bit(uint8_t bit) {
  if (bit) {
    rx_ones++;
    if (rx_ones >= 7) {                              /* abort */
      rx_in_frame = false; rx_flen = 0; rx_nbits = 0; rx_ones = 0;
      stat_rx_errors++;
      return;
    }
  } else {
    if (rx_ones == 6) {                              /* flag 0x7E */
      if (rx_in_frame && rx_flen >= 17 && rx_nbits == 7) {
        uint16_t f = 0xFFFF;
        for (uint16_t i = 0; i < rx_flen; i++) f = fcs_update(f, rx_frame[i]);
        if (f == 0xF0B8) {
          kiss_send_frame(rx_frame, rx_flen - 2);
          stat_rx_frames++;
        } else {
          stat_rx_errors++;
        }
      }
      rx_in_frame = false; rx_flen = 0; rx_nbits = 0; rx_ones = 0;
      return;
    }
    if (rx_ones == 5) { rx_ones = 0; return; }       /* stuffed bit */
    rx_ones = 0;
  }
  rx_cur = (rx_cur >> 1) | (bit << 7);
  if (++rx_nbits == 8) {
    rx_nbits = 0;
    if (!rx_in_frame) { rx_in_frame = true; rx_flen = 0; }
    if (rx_flen < sizeof(rx_frame)) rx_frame[rx_flen++] = rx_cur;
  }
}

static void modem_rx_sample(int16_t raw) {
  rx_dc += ((int32_t)raw - rx_dc) >> 6;
  int16_t x = (int16_t)(raw - rx_dc);
  rx_win[rx_pos] = x;
  int32_t im = 0, qm = 0, is = 0, qs = 0;
  for (uint8_t k = 0; k < 8; k++) {
    int16_t v = rx_win[(rx_pos + 8 - k) & 7];
    im += v * COS_M[k]; qm += v * SIN_M[k];
    is += v * COS_S[k]; qs += v * SIN_S[k];
  }
  rx_pos = (rx_pos + 1) & 7;
  int64_t em = (int64_t)im * im + (int64_t)qm * qm;
  int64_t es = (int64_t)is * is + (int64_t)qs * qs;
  uint8_t level = (em >= es);
  dcd_avg += ((em + es) - dcd_avg) >> 5;
  dcd = dcd_avg > DCD_THRESHOLD;
  if (level != last_level) {
    last_level = level;
    if (since_trans >= 6) dpll_phase = 0;
    since_trans = 0;
  } else if (since_trans < 200) {
    since_trans++;
  }
  if (dpll_phase == 4) {
    uint8_t bit = (level == last_bit_level) ? 1 : 0; /* NRZI decode */
    last_bit_level = level;
    hdlc_rx_bit(bit);
  }
  dpll_phase = (dpll_phase + 1) & 7;
}

/* ================= KISS HOST INPUT ================= */
static void kiss_command(uint8_t host, const uint8_t *d, uint16_t n) {
  KissHostParser *parser = host == KISS_HOST_USB ? &usb_kiss_parser :
      host == KISS_HOST_CLASSIC ? &classic_kiss_parser : &ble_kiss_parser;
  if (n < 1) return;
  uint8_t cmd = d[0] & 0x0F;
  if (cmd != 0x00 && n < 2) return;
  switch (cmd) {
    case 0x00: {
      if (n < 2) return;
      const uint16_t l = n - 1;
      if (!tnc_tx_enqueue(d + 1, l)) {
        memcpy(parser->pending_frame, d + 1, l);
        parser->pending_len = l;
        parser->pending = true;
        stat_kiss_queue_backpressure++;
      }
      break;
    }
    case 0x01: cfg_txdelay_ms  = (uint16_t)d[1] * 10; break;
    case 0x02: cfg_persist     = d[1]; break;
    case 0x03: cfg_slottime_ms = (uint16_t)d[1] * 10; break;
    case 0x05: cfg_fullduplex  = d[1] != 0; break;
    default: break;
  }
}

static void kiss_host_byte(uint8_t host, uint8_t b) {
  KissHostParser *parser = host == KISS_HOST_USB ? &usb_kiss_parser :
      host == KISS_HOST_CLASSIC ? &classic_kiss_parser : &ble_kiss_parser;
  if (b == KISS_FEND) {
    if (parser->in_frame && parser->len > 0 && !parser->discard_frame &&
        !parser->escaped) {
      kiss_command(host, parser->buf, parser->len);
    } else if (parser->discard_frame || parser->escaped) {
      stat_kiss_input_drops++;
    }
    parser->in_frame = true;
    parser->len = 0;
    parser->escaped = false;
    parser->discard_frame = false;
    return;
  }
  if (!parser->in_frame || parser->discard_frame) return;
  if (parser->escaped) {
    if (b == KISS_TFEND) b = KISS_FEND;
    else if (b == KISS_TFESC) b = KISS_FESC;
    else {
      parser->escaped = false;
      parser->discard_frame = true;
      return;
    }
    parser->escaped = false;
  } else if (b == KISS_FESC) {
    parser->escaped = true;
    return;
  }
  if (parser->len < sizeof(parser->buf)) {
    parser->buf[parser->len++] = b;
  } else {
    parser->discard_frame = true;
  }
}

static void kiss_service_pending(uint8_t host) {
  KissHostParser *parser = host == KISS_HOST_USB ? &usb_kiss_parser :
      host == KISS_HOST_CLASSIC ? &classic_kiss_parser : &ble_kiss_parser;
  if (!parser->pending || txq_count >= TXQ_LEN) return;
  if (tnc_tx_enqueue(parser->pending_frame, parser->pending_len)) {
    parser->pending = false;
    parser->pending_len = 0;
  }
}

static void kiss_service_pending_hosts(void) {
  const uint8_t start = pending_service_next;
  for (uint8_t offset = 0; offset < 3 && txq_count < TXQ_LEN; offset++) {
    const uint8_t index = (start + offset) % 3;
    KissHostParser *parser = index == KISS_HOST_USB ? &usb_kiss_parser :
        index == KISS_HOST_CLASSIC ? &classic_kiss_parser : &ble_kiss_parser;
    if (!parser->pending) continue;
    kiss_service_pending(index);
    pending_service_next = (index + 1) % 3;
  }
}

static uint8_t tnc_txq_pending(void) {
  return txq_count;
}

/* ================================================================== */
/* ======================= ARDUINO HAL (3.x) ======================== */
/* ================================================================== */
#ifndef HOST_TEST

#if ENABLE_BT_CLASSIC
BluetoothSerial SerialBT;
#endif

/* ---------- BLE (Mobilinkd-compatible KISS profile) ---------- */
#if ENABLE_BT_BLE
#define BLE_SVC_UUID   "00000001-ba2a-46c9-ae49-01b0961f68bb"
#define BLE_CHAR_READ  "00000002-ba2a-46c9-ae49-01b0961f68bb"
#define BLE_CHAR_WRITE "00000003-ba2a-46c9-ae49-01b0961f68bb"

static BLECharacteristic *ble_char_tx = NULL;
static volatile bool ble_connected = false;
static volatile uint16_t ble_mtu = 23;
static uint8_t  ble_buf[180];
static uint16_t ble_len = 0;

static uint8_t  ble_rq_buf[BLE_RXQ];
static volatile uint16_t ble_rq_h = 0, ble_rq_t = 0;
static volatile bool ble_rq_overflow = false;

class BleServerCB : public BLEServerCallbacks {
  void onConnect(BLEServer *)    { ble_connected = true; }
  void onDisconnect(BLEServer *) { ble_connected = false; BLEDevice::startAdvertising(); }
  void onMtuChanged(BLEServer *, esp_ble_gatts_cb_param_t *param) {
    ble_mtu = param->mtu.mtu;
  }
};

class BleWriteCB : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) {
    uint8_t *d = c->getData();
    size_t   n = c->getLength();
    for (size_t i = 0; i < n; i++) {
      if (ble_rq_overflow) break;
      uint16_t nx = (ble_rq_h + 1) % BLE_RXQ;
      if (nx == ble_rq_t) {
        ble_rq_overflow = true;
        break;
      }
      ble_rq_buf[ble_rq_h] = d[i];
      ble_rq_h = nx;
    }
  }
};

static void ble_init(void) {
  BLEDevice::init(BT_DEVICE_NAME);
  BLEDevice::setMTU(512);
  BLEServer *srv = BLEDevice::createServer();
  srv->setCallbacks(new BleServerCB());
  BLEService *svc = srv->createService(BLE_SVC_UUID);
  ble_char_tx = svc->createCharacteristic(BLE_CHAR_READ,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  ble_char_tx->addDescriptor(new BLE2902());
  BLECharacteristic *wr = svc->createCharacteristic(BLE_CHAR_WRITE,
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  wr->setCallbacks(new BleWriteCB());
  svc->start();
  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SVC_UUID);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();
}

/* notify in MTU-sized chunks (default MTU 23 -> 20-byte payload) */
static void ble_flush(void) {
  if (ble_connected && ble_len > 0 && ble_char_tx) {
    uint16_t chunk = (ble_mtu > 3) ? (ble_mtu - 3) : 20;
    if (chunk > sizeof(ble_buf)) chunk = sizeof(ble_buf);
    uint16_t off = 0;
    while (off < ble_len) {
      uint16_t n = ble_len - off;
      if (n > chunk) n = chunk;
      ble_char_tx->setValue(ble_buf + off, n);
      ble_char_tx->notify();
      off += n;
    }
  }
  ble_len = 0;
}
#endif /* ENABLE_BT_BLE */

/* ---------- host output fan-out ---------- */
void hal_host_write(uint8_t b) {
#if ENABLE_USB_KISS
  Serial.write(b);
#endif
#if ENABLE_BT_CLASSIC
  if (SerialBT.hasClient()) SerialBT.write(b);
#endif
#if ENABLE_BT_BLE
  if (ble_connected) {
    if (ble_len >= sizeof(ble_buf)) ble_flush();
    ble_buf[ble_len++] = b;
  }
#endif
}

/* ---------- RX: adc_continuous (IDF5), 38400 Hz, decimate /4 ---------- */
static adc_continuous_handle_t adc_handle = NULL;

static void adc_init(void) {
  adc_continuous_handle_cfg_t hcfg = {
    .max_store_buf_size = 2048,
    .conv_frame_size    = 256,      /* multiple of SOC_ADC_DIGI_RESULT_BYTES */
  };
  ESP_ERROR_CHECK(adc_continuous_new_handle(&hcfg, &adc_handle));

  adc_digi_pattern_config_t pattern = {
    .atten     = ADC_ATTEN_DB_12,   /* ~3.1 V fs, same as old DB_11 */
    .channel   = PIN_RX_ADC_CH,
    .unit      = ADC_UNIT_1,
    .bit_width = ADC_BITWIDTH_12,
  };
  adc_continuous_config_t cfg = {
    .pattern_num    = 1,
    .adc_pattern    = &pattern,
    .sample_freq_hz = ADC_RATE,
    .conv_mode      = ADC_CONV_SINGLE_UNIT_1,
    .format         = ADC_DIGI_OUTPUT_FORMAT_TYPE1,   /* ESP32 */
  };
  ESP_ERROR_CHECK(adc_continuous_config(adc_handle, &cfg));
  ESP_ERROR_CHECK(adc_continuous_start(adc_handle));
}

/* ---------- TX: DAC via new-API hardware timer ---------- */
static hw_timer_t *tx_timer = NULL;

static void FN_IRAM on_tx_timer(void) {
  dacWrite(PIN_TX_DAC, modem_tx_sample());
}

static void dac_init(void) {
  dacWrite(PIN_TX_DAC, 128);              /* inits oneshot DAC, idle mid-scale */
  /* New 3.x API: argument is the tick frequency in Hz.
     80 MHz / 26400 -> divider 3030 -> actual 26402.6 Hz (+0.01 %,
     tones shift < 0.2 Hz; well inside the validated +/-1 % window). */
  tx_timer = timerBegin(TX_RATE);
  if (tx_timer) {
    timerAttachInterrupt(tx_timer, &on_tx_timer);   /* no edge arg in 3.x */
    timerAlarm(tx_timer, 1, true, 0);               /* every tick, forever */
  }
}

/* ---------- setup / loop ---------- */
static uint8_t  adc_dma_buf[512];
static uint8_t  rx_decim = 0;
static uint32_t tx_start_ms = 0;
static uint32_t csma_retry_ms = 0;

void setup() {
  pinMode(PIN_PTT, OUTPUT);
  digitalWrite(PIN_PTT, LOW);
  pinMode(PIN_LED_DCD, OUTPUT);
  digitalWrite(PIN_LED_DCD, LOW);
  Serial.begin(USB_BAUD);
  adc_init();
  dac_init();
#if ENABLE_BT_CLASSIC
  SerialBT.begin(BT_DEVICE_NAME);
#endif
#if ENABLE_BT_BLE
  ble_init();
#endif
#if BOOT_BANNER && ENABLE_USB_KISS
  Serial.println("ESP32 KISS TNC 1200 ready (core 3.x)");
#endif
}

void loop() {
  /* 1. drain ADC DMA; decimate 38400 -> 9600; skip demod while TX */
  uint32_t ret_num = 0;
  esp_err_t r = adc_continuous_read(adc_handle, adc_dma_buf,
                                    sizeof(adc_dma_buf), &ret_num, 20);
  if ((r == ESP_OK || r == ESP_ERR_TIMEOUT) && ret_num > 0 && !tx_active) {
    for (uint32_t i = 0; i + SOC_ADC_DIGI_RESULT_BYTES <= ret_num;
         i += SOC_ADC_DIGI_RESULT_BYTES) {
      adc_digi_output_data_t *p = (adc_digi_output_data_t *)&adc_dma_buf[i];
      if (p->type1.channel != PIN_RX_ADC_CH) continue;
      if ((rx_decim++ & 3) == 0)
        modem_rx_sample((int16_t)p->type1.data);
    }
  }

  /* 2. Host -> TNC. A full TX queue holds one complete frame per host and
     stops consuming that host's input until a queue slot opens. */
  kiss_service_pending_hosts();
#if ENABLE_BT_BLE
  if (ble_rq_overflow) {
    stat_kiss_input_drops++;
    ble_rq_t = ble_rq_h;
    ble_kiss_parser.len = 0;
    ble_kiss_parser.escaped = false;
    ble_kiss_parser.in_frame = false;
    ble_kiss_parser.discard_frame = false;
    ble_rq_overflow = false;
  }
#endif
#if ENABLE_USB_KISS
  for (uint16_t budget = 0; budget < 512 && Serial.available() &&
       !usb_kiss_parser.pending; budget++) {
    kiss_host_byte(KISS_HOST_USB, (uint8_t)Serial.read());
  }
#endif
#if ENABLE_BT_CLASSIC
  for (uint16_t budget = 0; budget < 512 && SerialBT.available() &&
       !classic_kiss_parser.pending; budget++) {
    kiss_host_byte(KISS_HOST_CLASSIC, (uint8_t)SerialBT.read());
  }
#endif
#if ENABLE_BT_BLE
  for (uint16_t budget = 0; budget < 512 && ble_rq_t != ble_rq_h &&
       !ble_kiss_parser.pending; budget++) {
    kiss_host_byte(KISS_HOST_BLE, ble_rq_buf[ble_rq_t]);
    ble_rq_t = (ble_rq_t + 1) % BLE_RXQ;
  }
#endif

  /* 3. p-persistent CSMA */
  if (!tx_active && tnc_txq_pending() > 0 &&
      (int32_t)(millis() - csma_retry_ms) >= 0) {
    if (cfg_fullduplex || !dcd) {
      if ((esp_random() & 0xFF) < cfg_persist) {
        if (tnc_tx_begin()) {
          tx_start_ms = millis();
          stat_tx_frames++;
        }
      } else {
        csma_retry_ms = millis() + cfg_slottime_ms;
      }
    }
  }

  /* 4. TX watchdog */
  if (tx_active && (millis() - tx_start_ms) > TX_WATCHDOG_MS) tnc_tx_abort();

  /* 5. outputs */
  digitalWrite(PIN_PTT, ptt_on ? HIGH : LOW);
  static uint32_t observedInputDrops = 0;
  static uint32_t dropLedUntilMs = 0;
  static bool dropAlertActive = false;
  const uint32_t now = millis();
  if (stat_kiss_input_drops != observedInputDrops) {
    observedInputDrops = stat_kiss_input_drops;
    dropLedUntilMs = now + 600;
    dropAlertActive = true;
  }
  if (dropAlertActive && static_cast<int32_t>(now - dropLedUntilMs) >= 0) {
    dropAlertActive = false;
  }
  /* Briefly blink the DCD LED to expose discarded input without corrupting KISS. */
  const bool dropAlert = dropAlertActive;
  const bool ledOn = dropAlert ? ((now / 100) & 1) == 0 : dcd;
  digitalWrite(PIN_LED_DCD, ledOn ? HIGH : LOW);
#if ENABLE_BT_BLE
  ble_flush();
#endif
}
#endif /* HOST_TEST */