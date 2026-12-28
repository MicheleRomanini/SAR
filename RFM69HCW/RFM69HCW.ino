static constexpr int TOWER_SUBNET = 102;  // 192.168.SUBNET.0/24; edit per box.
static const char ADMIN_PASSWORD[] = "GoodDay2";  // HTTPS only, 8..63 chars.

/*
 * 76 67 65 6c 2f 65 69 6d 31 2d 66 72 69 65 6e 64 6c 79
 * ESP32-C3 + RFM69HCW - VERSION 7 / GATEWAY POLICY FOUNDATION
 * Independently maintained from our V6A4 radio/KISS baseline. No third-party
 * gateway source is included. V6A4 and earlier remain unchanged as fallbacks.
 * V7 is a bench candidate until compiled, host-tested and physically validated.
 *
 * FIRST BOOT / FACTORY DEFAULT:
 *   - SSID is WiFi-tower-<subnet>; public WiFi is OPEN, no WiFi password.
 *   - The second line above is the unique per-node HTTPS administration password.
 *   - Ten WiFi stations may associate; eight bounded KISS service clients are
 *     supported in total, leaving socket capacity for HTTPS management.
 *   - New node IDs are I + three eFuse hex digits + two subnet digits.
 *   - Existing V5/V6A saved identities remain unchanged when upgrading.
 *   - A later subnet change does not silently rename the AX.25 node identity.
 *
 * V7 regulatory-policy additions:
 *   - ISM starts with compression and encryption PERMISSION enabled.
 *   - /ham CALL [COMPRESSION] [ENCRYPTION] declares a licensed ham profile;
 *     the mode, callsign and ham frequency persist in NVS across reboots.
 *     With CALL alone both permissions are OFF; either token may be used alone.
 *   - /ism clears both the persisted mode and the saved ham licence, returning
 *     the node to an unlicensed ISM-only state at the fixed 434.500 MHz channel.
 *   - Authenticated HTTPS controls independently change active-profile permissions.
 *   - A permission-only change drops queued RNS frames and closes every RNS-KISS
 *     client, but leaves legacy AX.25 KISS clients connected. Applications must
 *     reconnect and re-establish any Reticulum Links under the new policy.
 *   - A mode or identity change retains the stronger full KISS/RNS teardown.
 *   - Transform permissions and policy alerts remain session-only; reboot restores
 *     the persisted regulatory mode and callsign with safe permissions.
 *   - These flags AUTHORIZE future transforms. V7 does NOT compress, decompress,
 *     encrypt, decrypt, classify or rewrite raw RNS payloads. Existing RNS packets
 *     pass unchanged. Full Reticulum routing/transport and payload-policy
 *     classification are NOT implemented yet; these flags alone do not establish
 *     regulatory compliance for end-to-end encrypted application traffic.
 *
 * Retained V6A4 services and diagnostics:
 *   - Multi-user complete-AX.25 KISS-TCP on port 8001, without an idle lease.
 *   - BLE GATT KISS for Chrome/Android using the root index.html UUID profile.
 *   - Multi-user plain-RNS KISS-TCP on port 8002 for direct Reticulum TCPClient.
 *   - RNS packets are wrapped in AX.25 UI on TX and unwrapped/fanned out on RX.
 *   - Reticulum uses fixed_mtu=500; up to 564 information bytes are supported
 *     only on this extended service. Legacy host/console traffic remains <=256.
 *   - Non-blocking TARGETED /stress TO CALL BAND|AMOUNT finite or UNLIMIT tests.
 *   - Silent receive-only clients use TCP keepalive, not an application timeout.
 *   - Built-in /ping, automatic PONG, /listen and targeted stress diagnostics.
 *   - HTTPS management and authenticated GET /status.json.
 *   - Replace the shared bench certificate/key before real deployment.
 *
 * Radio, modulation, power lock and source-identity enforcement are unchanged.
 *
 * Radio link (unchanged from V5):
 *   - 9600 bps AX.25, software G3RUH, continuous FSK, half duplex.
 *   - 434.500 MHz default, 4.8 kHz deviation, Gaussian BT=0.5.
 *   - Every TX still passes the V5 frequency, power and register-readback gate.
 *
 * Stage 6A adds standard KISS over the native USB serial connection:
 *   - Boot remains in the V5-compatible text console. Enter /kiss to switch.
 *   - KISS port 0 data frames contain a complete AX.25 frame WITHOUT FCS.
 *   - TX validates the address layout, appends FCS, and performs G3RUH encoding.
 *   - RX verifies FCS and emits the AX.25 frame without FCS to the KISS host.
 *   - FEND/FESC transparency, bounded 12-frame TX queue and host backpressure.
 *   - P-persistent CSMA uses KISS P/SlotTime and configurable RSSI carrier sense.
 *   - Full duplex is refused: this hardware and radio path are half duplex.
 *   - Standard Return frame C0 FF C0 exits KISS and restores the text console.
 *   - All diagnostics are suppressed while KISS is active: USB carries binary
 *     KISS only, never banners, debug messages, RSSI text or command echoes.
 *   - For identity enforcement, the AX.25 source callsign in every host-supplied
 *     frame must match the active /src identity (the host controls its SSID).
 *
 * KISS defaults on entry follow the original protocol: TXDELAY=50 (500 ms),
 * P=63, SlotTime=10 (100 ms), TXTail=0, half duplex. Console-mode transmissions
 * retain the V5 preamble/timing defaults after returning from KISS.
 *
 * Regulatory behavior:
 *   - Italian ISM profile: legacy label f2, current ERC/REC 70-03 label g3.
 *   - ISM frequency is fixed at 434.500 MHz (inside 434.040-434.790 MHz) and
 *     cannot be changed by the operator. 10 mW e.r.p., no duty-cycle requirement,
 *     maximum occupied bandwidth 25 kHz (ERC/REC 70-03, 9 October 2026).
 *   - Licensed-ham profile: 430-440 MHz bounds and mandatory callsign.
 *     The operator selects any frequency in 430-440 MHz and remains responsible
 *     for band-plan and licence obligations; this is not a licence verifier.
 *   - A declared ham licence persists across reboots until /ism or factory reset.
 *   - NVS namespace and configuration schema remain compatible with V5.
 *
 * ABSOLUTE BENCH HARDWARE LOCK:
 *   Effective conducted power is ALWAYS min(regulatory allowance, -2 dBm).
 *   Do not change RADIO_BENCH_POWER_DBM until the dedicated radio regulator
 *   is fitted and the power architecture has been revalidated.
 *
 * Wiring (unchanged):
 *   SCK GPIO4, MISO GPIO5, MOSI GPIO6, NSS GPIO7, DIO0 GPIO3, RST GPIO10,
 *   DIO1 GPIO0, DIO2 GPIO1 (1k series resistor recommended on DIO2).
 *   Never transmit without a suitable 433 MHz antenna or dummy load.
 *
 * Host console / USB KISS serial settings: 115200 baud, 8N1, no flow control.
 * ESP32-C3 provides Bluetooth LE (not Bluetooth Classic); BLE and Wi-Fi share
 * the 2.4 GHz radio and must be coexistence-tested under real traffic.
 *
 * Build: ESP32 Arduino core 3.0.7, RadioLib 8.0.0, 4 MB flash, custom
 * partition scheme using the partitions.csv beside this sketch (no OTA).
 * Reticulum 1.6 TCPClientInterface: kiss_framing=True, target_port=8002,
 * target_host=192.168.<subnet>.1, fixed_mtu=500, bitrate=9600.
 *
 * SINGLE-FILE MODULE MAP — no companion source files are required.
 * Search for the exact "MODULE nn" label to work on one functional area only:
 *   MODULE 01  Hardware, radio policy and half-duplex radio control
 *   MODULE 02  AX.25 addresses, FCS, HDLC and G3RUH framing
 *   MODULE 03  KISS USB/TCP framing, parameters and shared TX queue
 *   MODULE 04  WiFi, TCP clients, HTTPS and tower networking
 *   MODULE 05  Reticulum raw-RNS <-> AX.25 adaptation and fanout
 *   MODULE 06  Operator console, commands and diagnostics
 *   MODULE 07  Targeted stress generator, receiver and measurements
 *   MODULE 08  Arduino setup() and loop()
 * These are logical modules inside one .ino; they do not change linkage or
 * require a new build layout. Radio policy remains shared by every TX path.
 */

#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiServer.h>
#include <WiFiClient.h>
#include <lwip/sockets.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "esp_random.h"
#include "esp_http_server.h"
#include "esp_https_server.h"
#include "mbedtls/base64.h"
#include <ctype.h>
#include <string.h>
#include <stdio.h>

// =============================================================================
// MODULE 01 — HARDWARE, RADIO POLICY AND HALF-DUPLEX CONTROL
// Pin map, RFM69 access, regulatory enforcement and radio turnaround.
// =============================================================================

static constexpr uint8_t PIN_RADIO_SCK  = 4;
static constexpr uint8_t PIN_RADIO_MISO = 5;
static constexpr uint8_t PIN_RADIO_MOSI = 6;
static constexpr uint8_t PIN_RADIO_NSS  = 7;
static constexpr uint8_t PIN_RADIO_DIO0 = 3;
static constexpr uint8_t PIN_RADIO_RST  = 10;
static constexpr uint8_t PIN_RADIO_DIO1 = 0;
static constexpr uint8_t PIN_RADIO_DIO2 = 1;

// -----------------------------------------------------------------------------
// Conservative radio configuration
// -----------------------------------------------------------------------------

static constexpr uint32_t DEFAULT_FREQUENCY_HZ = 434500000UL;
static constexpr uint32_t ISM_FIXED_FREQUENCY_HZ = DEFAULT_FREQUENCY_HZ;
static constexpr uint32_t RADIO_BIT_RATE_BPS = 9600UL;
static constexpr uint32_t RADIO_FREQ_DEV_HZ  = 4800UL;
static constexpr uint32_t RADIO_RX_BW_HZ     = 25000UL;

// Independent hard ceiling for the current no-external-regulator bench hardware.
// Never derive this value from NVS, a profile, a host command, or negotiation.
static constexpr int8_t RADIO_BENCH_POWER_DBM = -2;

// Integer regulatory mode constants avoid Arduino .ino auto-prototype issues.
static constexpr uint8_t REG_MODE_ISM = 0;
static constexpr uint8_t REG_MODE_HAM = 1;
static uint8_t regulatoryMode = REG_MODE_ISM;

// Italy ISM: ERC/REC 70-03 Annex 1, formerly f2, currently g3 (October 2026).
static constexpr uint32_t ISM_F2_MIN_HZ = 434040000UL;
static constexpr uint32_t ISM_F2_MAX_HZ = 434790000UL;
static constexpr uint32_t ISM_BAND_MIN_HZ = ISM_F2_MIN_HZ;
static constexpr uint32_t ISM_BAND_MAX_HZ = ISM_F2_MAX_HZ;
static constexpr int16_t ISM_MAX_ERP_DBM_X10 = 100;  // 10.0 dBm = 10 mW e.r.p.
static constexpr uint32_t ISM_MAX_OCCUPIED_BW_HZ = 25000UL;

// Conservative Italian 70 cm amateur allocation bounds used by this prototype.
static constexpr uint32_t HAM_MIN_HZ = 430000000UL;
static constexpr uint32_t HAM_MAX_HZ = 440000000UL;
static constexpr int16_t HAM_MODULE_MAX_DBM_X10 = 200;  // RFM69HCW ceiling only.

// A conservative Carson-rule check for 2FSK: 2 * (deviation + bit_rate / 2).
// It is a firmware admission gate, not a replacement for occupied-BW measurement.
static constexpr uint32_t CONSERVATIVE_MODULATION_BW_HZ =
    2UL * (RADIO_FREQ_DEV_HZ + (RADIO_BIT_RATE_BPS / 2UL));
static_assert(CONSERVATIVE_MODULATION_BW_HZ <= ISM_MAX_OCCUPIED_BW_HZ,
              "Baseline modulation does not fit the ISM 25 kHz gate");

// RFM69 register addresses used by diagnostics and optional AFC.
static constexpr uint8_t REG_OP_MODE       = 0x01;
static constexpr uint8_t REG_DATA_MODUL    = 0x02;
static constexpr uint8_t REG_BITRATE_MSB   = 0x03;
static constexpr uint8_t REG_BITRATE_LSB   = 0x04;
static constexpr uint8_t REG_FDEV_MSB      = 0x05;
static constexpr uint8_t REG_FDEV_LSB      = 0x06;
static constexpr uint8_t REG_FRF_MSB       = 0x07;
static constexpr uint8_t REG_FRF_MID       = 0x08;
static constexpr uint8_t REG_FRF_LSB       = 0x09;
static constexpr uint8_t REG_AFC_CTRL      = 0x0B;
static constexpr uint8_t REG_VERSION       = 0x10;
static constexpr uint8_t REG_PA_LEVEL      = 0x11;
static constexpr uint8_t REG_RX_BW         = 0x19;
static constexpr uint8_t REG_AFC_BW        = 0x1A;
static constexpr uint8_t REG_AFC_FEI       = 0x1E;
static constexpr uint8_t REG_AFC_MSB       = 0x1F;
static constexpr uint8_t REG_AFC_LSB       = 0x20;
static constexpr uint8_t REG_FEI_MSB       = 0x21;
static constexpr uint8_t REG_FEI_LSB       = 0x22;
static constexpr uint8_t REG_RSSI_VALUE    = 0x24;
static constexpr uint8_t REG_DIO_MAPPING_1 = 0x25;
static constexpr uint8_t REG_TEST_PA1      = 0x5A;
static constexpr uint8_t REG_TEST_PA2      = 0x5C;

static constexpr float RFM69_FSTEP_HZ = 61.03515625f;

// Expected register state for RadioLib setOutputPower(-2, true): PA1 only,
// PaLevel=16, and the +18..+20 dBm test-register boost disabled.
static constexpr uint8_t BENCH_PA_LEVEL_EXPECTED = 0x50;
static constexpr uint8_t BENCH_TEST_PA1_NORMAL   = 0x55;
static constexpr uint8_t BENCH_TEST_PA2_NORMAL   = 0x70;

// Integer radio-state constants are used instead of a custom enum so Arduino's
// generated function prototypes cannot refer to an undeclared enum type.
static constexpr uint8_t LINK_STARTING = 0;
static constexpr uint8_t LINK_RX       = 1;
static constexpr uint8_t LINK_TX       = 2;
static constexpr uint8_t LINK_ERROR    = 3;
static uint8_t linkState = LINK_STARTING;

// The console and binary KISS transport share native USB CDC. All ordinary
// printing goes through this sink so no text can contaminate an active KISS
// stream. Raw KISS output deliberately uses Serial.write() directly.
static bool usbKissActive = false;

class ConsoleSink {
 public:
  template <typename T> void print(const T& value) {
    if (!usbKissActive) Serial.print(value);
  }
  template <typename T> void print(const T& value, int format) {
    if (!usbKissActive) Serial.print(value, format);
  }
  template <typename T> void println(const T& value) {
    if (!usbKissActive) Serial.println(value);
  }
  template <typename T> void println(const T& value, int format) {
    if (!usbKissActive) Serial.println(value, format);
  }
  void println() {
    if (!usbKissActive) Serial.println();
  }
};

static ConsoleSink console;

// =============================================================================
// MODULE 02 — AX.25 / HDLC / G3RUH
// Addresses, FCS, bit stuffing, modulation framing and AX.25 validation.
// =============================================================================

static constexpr uint8_t AX25_FLAG = 0x7E;
static constexpr uint8_t AX25_CONTROL_UI = 0x03;
static constexpr uint8_t AX25_PID_NO_LAYER_3 = 0xF0;
static constexpr uint8_t AX25_SSID_RESERVED = 0x60;
static constexpr uint8_t AX25_SSID_EXT_END = 0x01;
static constexpr size_t AX25_CALLSIGN_LEN = 6;
static constexpr size_t LEGACY_AX25_MAX_INFO_LEN = 256;
// Reticulum 1.6 uses a standard 500-byte MTU. The extended service allows its
// documented KISS MTU (564) plus ordinary interface-authentication overhead.
static constexpr size_t RNS_MAX_INFO_LEN = 564;
static constexpr size_t AX25_MAX_INFO_LEN = RNS_MAX_INFO_LEN;
static constexpr size_t AX25_MAX_ADDRESS_COUNT = 10;
static constexpr size_t AX25_MIN_FRAME_BYTES = 17;  // Two addresses + control + FCS.
static constexpr size_t AX25_MIN_FRAME_NO_FCS_BYTES = AX25_MIN_FRAME_BYTES - 2;
static constexpr size_t AX25_MAX_FRAME_NO_FCS_BYTES =
    (AX25_MAX_ADDRESS_COUNT * (AX25_CALLSIGN_LEN + 1)) + 2 + AX25_MAX_INFO_LEN;
static constexpr size_t LEGACY_AX25_MAX_FRAME_NO_FCS_BYTES =
    (AX25_MAX_ADDRESS_COUNT * (AX25_CALLSIGN_LEN + 1)) + 2 + LEGACY_AX25_MAX_INFO_LEN;
static constexpr size_t RX_FRAME_MAX_BYTES = AX25_MAX_FRAME_NO_FCS_BYTES + 2;

// Console TX retains V5 timing. KISS entry installs protocol-standard defaults.
static constexpr size_t PREAMBLE_FLAG_BYTES = 16;
static constexpr size_t TRAILING_FLAG_BYTES = 4;
static constexpr size_t KISS_FLAGS_PER_10MS = RADIO_BIT_RATE_BPS / 100UL / 8UL;
static constexpr size_t KISS_MAX_TIMING_FLAG_BYTES = 255UL * KISS_FLAGS_PER_10MS;

static constexpr size_t AX25_FRAME_MAX_BYTES = AX25_MAX_FRAME_NO_FCS_BYTES + 2;
static constexpr size_t HDLC_MAX_STUFFED_BITS =
    (AX25_FRAME_MAX_BYTES * 8) + ((AX25_FRAME_MAX_BYTES * 8) / 5) + 16;
static constexpr size_t TX_BITSTREAM_MAX_BITS =
    ((2 * KISS_MAX_TIMING_FLAG_BYTES) * 8) + HDLC_MAX_STUFFED_BITS + 16;
static constexpr size_t TX_BITSTREAM_MAX_BYTES = (TX_BITSTREAM_MAX_BITS + 7) / 8;

static_assert(AX25_MAX_FRAME_NO_FCS_BYTES == 636, "Unexpected extended AX.25/KISS MTU");
static_assert(TX_BITSTREAM_MAX_BYTES <= 7000, "TX bitstream buffer too large");

// G3RUH self-synchronizing scrambler: 1 + x^12 + x^17.
static constexpr uint32_t G3RUH_SCRAMBLER_POLY = 0x00010800UL;
static constexpr uint32_t G3RUH_SCRAMBLER_INIT = 0x00000000UL;

// -----------------------------------------------------------------------------
// Radio instance and low-level SPI access
// -----------------------------------------------------------------------------

static SPISettings radioSpiSettings(1000000, MSBFIRST, SPI_MODE0);
RF69 radio = new Module(
    PIN_RADIO_NSS,
    PIN_RADIO_DIO0,
    PIN_RADIO_RST,
    RADIOLIB_NC,
    SPI,
    radioSpiSettings);

static uint8_t readRadioRegister(uint8_t reg) {
  SPI.beginTransaction(radioSpiSettings);
  digitalWrite(PIN_RADIO_NSS, LOW);
  SPI.transfer(reg & 0x7F);
  const uint8_t value = SPI.transfer(0x00);
  digitalWrite(PIN_RADIO_NSS, HIGH);
  SPI.endTransaction();
  return value;
}

static void writeRadioRegister(uint8_t reg, uint8_t value) {
  SPI.beginTransaction(radioSpiSettings);
  digitalWrite(PIN_RADIO_NSS, LOW);
  SPI.transfer(reg | 0x80);
  SPI.transfer(value);
  digitalWrite(PIN_RADIO_NSS, HIGH);
  SPI.endTransaction();
}

static void printRadioState(const __FlashStringHelper* prefix, int16_t state) {
  console.print(prefix);
  console.println(state);
}

static IRAM_ATTR uint8_t parity32(uint32_t value) {
  value ^= value >> 16;
  value ^= value >> 8;
  value ^= value >> 4;
  value ^= value >> 2;
  value ^= value >> 1;
  return value & 0x01;
}

// Dire Wolf-compatible reflected CRC-CCITT over normal, unreflected bytes.
static uint16_t ax25FcsCcitt(const uint8_t* data, size_t length) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < length; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 0x0001) ? ((crc >> 1) ^ 0x8408) : (crc >> 1);
    }
  }
  return crc ^ 0xFFFF;
}

// -----------------------------------------------------------------------------
// Operator configuration and TX bit stream
// -----------------------------------------------------------------------------

static char sourceCallsign[AX25_CALLSIGN_LEN + 1] = "ISM000";
static char ismNodeId[AX25_CALLSIGN_LEN + 1] = "ISM000";
static char licensedCallsign[AX25_CALLSIGN_LEN + 1] = "";
static char destCallsign[AX25_CALLSIGN_LEN + 1] = "CQ";
static char testMessage[LEGACY_AX25_MAX_INFO_LEN + 1] =
    "STAGE7 USB KISS BENCH TEST";

static uint32_t activeFrequencyHz = DEFAULT_FREQUENCY_HZ;
static uint32_t hamFrequencyHz = DEFAULT_FREQUENCY_HZ;
static int16_t antennaGainDbiX10 = 20;  // 2.0 dBi reference antenna.
static bool afcEnabled = false;
static uint8_t wifiSubnet = static_cast<uint8_t>(TOWER_SUBNET);

static Preferences preferences;
static bool preferencesReady = false;
static constexpr uint32_t CONFIG_VERSION = 1;

// Persisted regulatory profile: 0 = unlicensed ISM-only, 1 = licensed HAM.
static constexpr uint8_t PERSISTED_MODE_ISM = REG_MODE_ISM;
static constexpr uint8_t PERSISTED_MODE_HAM = REG_MODE_HAM;

// RNS transform permissions are deliberately session-scoped, not NVS settings.
// They authorize future gateway transforms; V7 never transforms raw RNS payloads.
static bool compressionAllowed = true;
static bool encryptionAllowed = true;
static uint32_t rnsPolicyGeneration = 1;
static uint32_t rnsPolicyChanges = 0;
static uint32_t rnsPolicySessionsClosed = 0;
static uint32_t rnsPolicyFramesDropped = 0;
static char lastPolicyAlert[160] =
    "BOOT: ISM compression and encryption permission ON; no transform implemented";

static uint32_t txPolicyRejections = 0;
static uint32_t txRegisterFaults = 0;

static uint8_t txBitstream[TX_BITSTREAM_MAX_BYTES];
static volatile size_t txBitLength = 0;
static volatile size_t txBitIndex = 0;
static volatile bool txBusy = false;
static volatile bool txDone = false;

static uint32_t txFramesQueued = 0;
static uint32_t txFramesStarted = 0;
static uint32_t txFramesCompleted = 0;
static uint32_t txStartFailures = 0;

// Active HDLC key-up/key-down flags. These are timing parameters, not NVS
// settings, and are reset to V5 defaults whenever the console is restored.
static uint16_t preambleFlagBytes = PREAMBLE_FLAG_BYTES;
static uint16_t trailingFlagBytes = TRAILING_FLAG_BYTES;

static int16_t csmaRssiThresholdDbm = -105;
static uint16_t csmaHangTimeMs = 100;
static bool csmaRuntimeOverride = false;
static constexpr uint32_t CCA_SAMPLE_INTERVAL_MS = 10;
static bool carrierBusy = false;
static uint32_t carrierBusyUntilMs = 0;
static uint32_t lastCcaSampleMs = 0;
static float carrierSenseRssiDbm = -127.0f;
static uint8_t carrierBusySamples = 0;
static uint32_t lastCarrierSenseLogMs = 0;
static bool csmaSlotScheduled = false;
static uint32_t nextCsmaSlotAtMs = 0;

// =============================================================================
// MODULE 03 — KISS TRANSPORT STATE
// Standard single-port KISS framing, parameters and shared radio TX queue.
// =============================================================================

static constexpr uint8_t KISS_FEND  = 0xC0;
static constexpr uint8_t KISS_FESC  = 0xDB;
static constexpr uint8_t KISS_TFEND = 0xDC;
static constexpr uint8_t KISS_TFESC = 0xDD;
static constexpr uint8_t KISS_CMD_DATA       = 0x00;
static constexpr uint8_t KISS_CMD_TXDELAY    = 0x01;
static constexpr uint8_t KISS_CMD_PERSIST    = 0x02;
static constexpr uint8_t KISS_CMD_SLOTTIME   = 0x03;
static constexpr uint8_t KISS_CMD_TXTAIL     = 0x04;
static constexpr uint8_t KISS_CMD_FULLDUPLEX = 0x05;
static constexpr uint8_t KISS_CMD_HARDWARE   = 0x06;
static constexpr uint8_t KISS_CMD_RETURN     = 0xFF;
static constexpr uint8_t KISS_DEFAULT_PERSISTENCE = 63;
static constexpr uint8_t KISS_DEFAULT_SLOTTIME_UNITS = 10;

static constexpr size_t KISS_TX_QUEUE_DEPTH = 12;
static uint8_t kissTxQueue[KISS_TX_QUEUE_DEPTH][AX25_MAX_FRAME_NO_FCS_BYTES];
static uint16_t kissTxQueueLength[KISS_TX_QUEUE_DEPTH];
static uint16_t kissTxQueuePreamble[KISS_TX_QUEUE_DEPTH];
static uint16_t kissTxQueueTrailing[KISS_TX_QUEUE_DEPTH];
static uint8_t kissTxQueuePersistence[KISS_TX_QUEUE_DEPTH];
static uint8_t kissTxQueueSlotTime[KISS_TX_QUEUE_DEPTH];
static uint8_t kissTxQueueOriginService[KISS_TX_QUEUE_DEPTH];
static uint8_t kissTxQueueOriginSlot[KISS_TX_QUEUE_DEPTH];
static uint16_t kissTxQueueOriginGeneration[KISS_TX_QUEUE_DEPTH];
static uint8_t kissTxQueueHead = 0;
static uint8_t kissTxQueueTail = 0;
static uint8_t kissTxQueueCount = 0;

static uint8_t kissInputBuffer[AX25_MAX_FRAME_NO_FCS_BYTES];
static uint16_t kissInputLength = 0;
static uint8_t kissCommandByte = 0;
static bool kissInFrame = false;
static bool kissHaveCommand = false;
static bool kissEscaped = false;
static bool kissInputOverflow = false;
static bool kissDiscardFrame = false;
static bool kissPendingFrame = false;
static uint8_t bleKissInputBuffer[AX25_MAX_FRAME_NO_FCS_BYTES];
static uint16_t bleKissInputLength = 0;
static uint8_t bleKissCommandByte = 0;
static bool bleKissInFrame = false;
static bool bleKissHaveCommand = false;
static bool bleKissEscaped = false;
static bool bleKissInputOverflow = false;
static bool bleKissPendingFrame = false;

static uint8_t kissTxDelayUnits = 50;
static uint8_t kissPersistence = KISS_DEFAULT_PERSISTENCE;
static uint8_t kissSlotTimeUnits = KISS_DEFAULT_SLOTTIME_UNITS;
static uint8_t kissTxTailUnits = 0;
static bool kissFullDuplexRequested = false;

static uint32_t kissTxFramesAccepted = 0;
static uint32_t kissTxFramesStarted = 0;
static uint32_t kissRxFramesDelivered = 0;
static uint32_t kissFramesDropped = 0;
static uint32_t kissProtocolErrors = 0;
static uint32_t kissUnsupportedCommands = 0;
static uint32_t kissIdentityRejections = 0;
static uint32_t kissParameterUpdates = 0;

// =============================================================================
// MODULE 04 — WIFI AND MULTI-USER TCP STATE
// Open tower AP, bounded client slots, service listeners and management state.
// =============================================================================

static constexpr uint16_t KISS_TCP_PORT = 8001;  // Complete AX.25 without FCS.
static constexpr uint16_t RNS_TCP_PORT = 8002;   // Plain RNS payload KISS.
static constexpr uint8_t WIFI_MAX_STATIONS = 10;
static constexpr uint8_t TCP_KISS_CAPACITY = 8; // Shared by ports 8001 and 8002.
static constexpr uint8_t TCP_SERVICE_NONE = 0;
static constexpr uint8_t TCP_SERVICE_LEGACY = 1;
static constexpr uint8_t TCP_SERVICE_RNS = 2;
static constexpr uint8_t ORIGIN_RF = 0;
static constexpr uint8_t ORIGIN_USB = 1;
static constexpr uint8_t ORIGIN_LEGACY_TCP = 2;
static constexpr uint8_t ORIGIN_RNS_TCP = 3;
static constexpr uint8_t ORIGIN_BLE = 4;
static constexpr uint8_t ORIGIN_LOCAL = 5;
// Transport liveness only: these probes carry no KISS or radio traffic.
static constexpr int KISS_TCP_KEEPALIVE_IDLE_SECONDS = 60;
static constexpr int KISS_TCP_KEEPALIVE_INTERVAL_SECONDS = 10;
static constexpr int KISS_TCP_KEEPALIVE_PROBE_COUNT = 3;
static constexpr uint8_t KISS_CHANNEL_NONE = 0;
static constexpr uint8_t KISS_CHANNEL_USB = 1;
static uint8_t activeKissChannel = KISS_CHANNEL_NONE;

struct TcpKissSlot {
  WiFiClient client;
  uint8_t service = TCP_SERVICE_NONE;
  uint16_t generation = 0;
  uint32_t rnsPolicyAtConnect = 0;
  uint32_t connectedAtMs = 0;
  uint16_t inputLength = 0;
  uint8_t commandByte = 0;
  bool inFrame = false;
  bool haveCommand = false;
  bool escaped = false;
  bool inputOverflow = false;
  bool pendingFrame = false;
  uint8_t txDelayUnits = 50;
  uint8_t persistence = 63;
  uint8_t slotTimeUnits = 10;
  uint8_t txTailUnits = 0;
  uint8_t inputBuffer[RNS_MAX_INFO_LEN];
};

static constexpr char KISS_BLE_SERVICE_UUID[] = "00000001-ba2a-46c9-ae49-01b0961f68bb";
static constexpr char KISS_BLE_NOTIFY_UUID[]  = "00000002-ba2a-46c9-ae49-01b0961f68bb";
static constexpr char KISS_BLE_WRITE_UUID[]   = "00000003-ba2a-46c9-ae49-01b0961f68bb";
static constexpr uint16_t BLE_KISS_RX_RING_SIZE = 1024;
static constexpr uint16_t BLE_KISS_RX_RING_MASK = BLE_KISS_RX_RING_SIZE - 1;
static constexpr uint16_t BLE_KISS_TX_RING_SIZE = 2048;
static constexpr uint16_t BLE_KISS_TX_RING_MASK = BLE_KISS_TX_RING_SIZE - 1;
static uint8_t bleKissRxRing[BLE_KISS_RX_RING_SIZE];
static uint8_t bleKissTxRing[BLE_KISS_TX_RING_SIZE];
static volatile uint16_t bleKissRxHead = 0;
static volatile uint16_t bleKissRxTail = 0;
static uint16_t bleKissTxHead = 0;
static uint16_t bleKissTxTail = 0;
static volatile bool bleKissRxOverflow = false;
static portMUX_TYPE bleKissRxMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool bleKissConnected = false;
static volatile bool bleKissConnectPending = false;
static volatile bool bleKissDisconnectPending = false;
static volatile uint32_t bleKissRxWriteEvents = 0;
static volatile uint32_t bleKissRxBytesReceived = 0;
static volatile uint16_t bleKissGeneration = 0;
static volatile uint16_t bleKissMtu = 23;
static BLECharacteristic* bleKissNotifyCharacteristic = nullptr;
static bool bleKissReady = false;
static uint8_t bleKissPersistence = 63;
static uint8_t bleKissSlotTimeUnits = 10;
static uint8_t bleKissTxDelayUnits = 50;
static uint8_t bleKissTxTailUnits = 0;
static uint32_t bleKissTxDropped = 0;
static uint32_t bleKissRxDropped = 0;
static uint32_t bleKissLastNotifyMs = 0;

class TowerBleServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer*) override {
    const uint16_t generation = static_cast<uint16_t>(bleKissGeneration + 1);
    bleKissGeneration = generation == 0 ? 1 : generation;
    bleKissPersistence = 63;
    bleKissSlotTimeUnits = 10;
    bleKissTxDelayUnits = 50;
    bleKissTxTailUnits = 0;
    bleKissConnected = true;
    bleKissConnectPending = true;
  }

  void onDisconnect(BLEServer*) override {
    bleKissConnected = false;
    bleKissDisconnectPending = true;
    BLEDevice::startAdvertising();
  }

#if defined(CONFIG_BLUEDROID_ENABLED)
  void onMtuChanged(BLEServer*, esp_ble_gatts_cb_param_t* parameter) override {
    bleKissMtu = parameter->mtu.mtu;
  }
#elif defined(CONFIG_NIMBLE_ENABLED)
  void onMtuChanged(BLEServer*, ble_gap_conn_desc*, uint16_t mtu) override {
    bleKissMtu = mtu;
  }
#endif
};

class TowerBleWriteCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* characteristic) override {
    const uint8_t* bytes = characteristic->getData();
    const size_t length = characteristic->getLength();
    portENTER_CRITICAL(&bleKissRxMux);
    for (size_t i = 0; i < length; i++) {
      const uint16_t next = (bleKissRxHead + 1) & BLE_KISS_RX_RING_MASK;
      if (next == bleKissRxTail) {
        bleKissRxOverflow = true;
        break;
      }
      bleKissRxRing[bleKissRxHead] = bytes[i];
      bleKissRxHead = next;
    }
    bleKissRxWriteEvents = bleKissRxWriteEvents + 1;
    bleKissRxBytesReceived = bleKissRxBytesReceived + length;
    portEXIT_CRITICAL(&bleKissRxMux);
  }
};

// Explicit declarations prevent Arduino's early auto-prototypes from referring
// to TcpKissSlot before the structure above has been declared.
static void resetTcpSlotParser(TcpKissSlot& slot);
static void appendTcpKissInputByte(TcpKissSlot& slot, uint8_t value);

static TcpKissSlot tcpSlots[TCP_KISS_CAPACITY];
static uint32_t tcpKissRejectedConnections = 0;
static uint32_t tcpSlowClientDisconnects = 0;
static uint32_t rnsTxFramesAccepted = 0;
static uint32_t rnsRxFramesReceived = 0;
static uint32_t rnsRxDeliveries = 0;
static uint32_t rnsLocalDeliveries = 0;
static uint32_t rnsFramesDropped = 0;
static WiFiServer kissTcpServer(KISS_TCP_PORT);
static WiFiServer rnsTcpServer(RNS_TCP_PORT);
static httpd_handle_t managementHttps = nullptr;
static bool towerNetworkReady = false;

static uint8_t activeTcpClients(uint8_t service = TCP_SERVICE_NONE) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < TCP_KISS_CAPACITY; i++) {
    if (tcpSlots[i].service != TCP_SERVICE_NONE &&
        (service == TCP_SERVICE_NONE || tcpSlots[i].service == service)) count++;
  }
  return count;
}

static bool legacyTcpActive() { return activeTcpClients(TCP_SERVICE_LEGACY) > 0; }
static bool rnsTcpActive() { return activeTcpClients(TCP_SERVICE_RNS) > 0; }

static constexpr uint8_t MGMT_NONE = 0;
static constexpr uint8_t MGMT_ISM = 1;
static constexpr uint8_t MGMT_HAM = 2;
static constexpr uint8_t MGMT_SUBNET = 3;
static constexpr uint8_t MGMT_RELEASE_KISS = 4;
static constexpr uint8_t MGMT_POLICY = 5;
static constexpr uint8_t MGMT_HAM_FREQ = 6;
static volatile uint8_t managementAction = MGMT_NONE;
static char managementArgument[48] = "";
static uint32_t subnetRestartAt = 0;

static bool kissAnyActive() {
  return usbKissActive || activeTcpClients() > 0 || bleKissConnected;
}

static void closeAllTcpClients(const __FlashStringHelper* reason);
static void closeTcpSlot(uint8_t index, const __FlashStringHelper* reason);
static void stopStress(const __FlashStringHelper* reason, bool finishCurrent = true);

static const uint8_t towerServerCert[] = {
    0x30, 0x82, 0x03, 0x4D, 0x30, 0x82, 0x02, 0x35, 0xA0, 0x03, 0x02, 0x01,
    0x02, 0x02, 0x14, 0x7A, 0xD6, 0x9C, 0x57, 0x3C, 0x19, 0xE7, 0x03, 0x8F,
    0x94, 0xEF, 0xFA, 0x96, 0xB3, 0x23, 0xE8, 0x7C, 0x31, 0xA9, 0x9D, 0x30,
    0x0D, 0x06, 0x09, 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0B,
    0x05, 0x00, 0x30, 0x36, 0x31, 0x13, 0x30, 0x11, 0x06, 0x03, 0x55, 0x04,
    0x03, 0x0C, 0x0A, 0x57, 0x69, 0x46, 0x69, 0x2D, 0x74, 0x6F, 0x77, 0x65,
    0x72, 0x31, 0x1F, 0x30, 0x1D, 0x06, 0x03, 0x55, 0x04, 0x0A, 0x0C, 0x16,
    0x45, 0x6D, 0x65, 0x72, 0x67, 0x65, 0x6E, 0x63, 0x79, 0x20, 0x50, 0x61,
    0x63, 0x6B, 0x65, 0x74, 0x20, 0x54, 0x6F, 0x77, 0x65, 0x72, 0x30, 0x1E,
    0x17, 0x0D, 0x32, 0x36, 0x31, 0x32, 0x30, 0x33, 0x32, 0x30, 0x34, 0x37,
    0x34, 0x38, 0x5A, 0x17, 0x0D, 0x33, 0x36, 0x31, 0x31, 0x33, 0x30, 0x32,
    0x30, 0x34, 0x37, 0x34, 0x38, 0x5A, 0x30, 0x36, 0x31, 0x13, 0x30, 0x11,
    0x06, 0x03, 0x55, 0x04, 0x03, 0x0C, 0x0A, 0x57, 0x69, 0x46, 0x69, 0x2D,
    0x74, 0x6F, 0x77, 0x65, 0x72, 0x31, 0x1F, 0x30, 0x1D, 0x06, 0x03, 0x55,
    0x04, 0x0A, 0x0C, 0x16, 0x45, 0x6D, 0x65, 0x72, 0x67, 0x65, 0x6E, 0x63,
    0x79, 0x20, 0x50, 0x61, 0x63, 0x6B, 0x65, 0x74, 0x20, 0x54, 0x6F, 0x77,
    0x65, 0x72, 0x30, 0x82, 0x01, 0x22, 0x30, 0x0D, 0x06, 0x09, 0x2A, 0x86,
    0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x01, 0x05, 0x00, 0x03, 0x82, 0x01,
    0x0F, 0x00, 0x30, 0x82, 0x01, 0x0A, 0x02, 0x82, 0x01, 0x01, 0x00, 0xD8,
    0x5C, 0x99, 0x7A, 0x7F, 0xE4, 0x39, 0xED, 0x69, 0x82, 0x41, 0xA3, 0xD3,
    0xE2, 0xA6, 0xB4, 0xE8, 0x2E, 0x9E, 0xBA, 0x0D, 0x78, 0xD9, 0xD7, 0xE3,
    0x12, 0x7E, 0xD1, 0x59, 0xE4, 0xCD, 0x55, 0x67, 0xC8, 0x4E, 0x05, 0x52,
    0x88, 0xEF, 0x40, 0xC0, 0x5B, 0x13, 0xFB, 0x72, 0xCA, 0xCE, 0xF8, 0x95,
    0xD0, 0xEC, 0xC2, 0xDE, 0xEA, 0x54, 0xFF, 0x8E, 0x70, 0x7A, 0x50, 0xDD,
    0x91, 0xC6, 0xAE, 0xDB, 0xEC, 0x5B, 0x7B, 0xA9, 0xDC, 0xC1, 0x7D, 0xA6,
    0x20, 0x6A, 0xA0, 0x61, 0xD8, 0x39, 0xC1, 0x20, 0xF7, 0x3B, 0x15, 0x92,
    0xA9, 0x5D, 0x97, 0x4D, 0x92, 0x4C, 0x8F, 0xD2, 0xF7, 0xD1, 0x50, 0xA7,
    0x47, 0x88, 0xB6, 0x3C, 0xE6, 0xA4, 0xF8, 0x33, 0xDF, 0xD5, 0xC1, 0x29,
    0xD7, 0xA2, 0x2B, 0xD1, 0xB4, 0x4D, 0x38, 0xEF, 0x22, 0x2C, 0xC1, 0x1B,
    0xF3, 0x0B, 0x83, 0x31, 0xC1, 0xD1, 0x61, 0x94, 0xFD, 0xC9, 0x95, 0x47,
    0x88, 0x9D, 0x2D, 0x11, 0xEA, 0x8F, 0xC1, 0xE3, 0x21, 0xA5, 0x8F, 0xDC,
    0xCA, 0x28, 0x67, 0xCA, 0xD8, 0xF4, 0xCC, 0x08, 0xB1, 0x95, 0x18, 0xB8,
    0xD5, 0xFF, 0xD8, 0xC4, 0x19, 0xCB, 0x47, 0x91, 0x19, 0xC7, 0x09, 0xD7,
    0xB7, 0xEA, 0xB7, 0xF4, 0xFE, 0xAE, 0x79, 0xC8, 0xF2, 0xE9, 0x4F, 0x5A,
    0xC5, 0x1E, 0x4B, 0x28, 0x6F, 0x86, 0xF9, 0xB3, 0x07, 0xB3, 0x23, 0x8F,
    0xD9, 0x8E, 0x0B, 0xA3, 0x2E, 0x60, 0x16, 0x3F, 0xA1, 0x99, 0xEC, 0xD2,
    0xAB, 0xDF, 0xD8, 0xBC, 0x50, 0x24, 0x44, 0x5B, 0xCF, 0xB8, 0xF5, 0xA7,
    0xC6, 0x8F, 0xC1, 0xE0, 0x84, 0xB4, 0x86, 0xC5, 0x76, 0xF3, 0x1A, 0xC2,
    0x9B, 0xD1, 0x2C, 0xF7, 0x6B, 0xC6, 0xF5, 0x0B, 0x80, 0x60, 0x2C, 0x8E,
    0x9B, 0xAC, 0x10, 0x9C, 0x19, 0x31, 0xAD, 0x8C, 0x4B, 0x9F, 0x66, 0x1F,
    0x9B, 0xA4, 0xA7, 0x02, 0x03, 0x01, 0x00, 0x01, 0xA3, 0x53, 0x30, 0x51,
    0x30, 0x1D, 0x06, 0x03, 0x55, 0x1D, 0x0E, 0x04, 0x16, 0x04, 0x14, 0x62,
    0xAC, 0x43, 0x45, 0x15, 0xFE, 0xAF, 0x90, 0x1B, 0x52, 0x46, 0x46, 0x00,
    0x88, 0xFC, 0x81, 0x76, 0x56, 0xE2, 0x04, 0x30, 0x1F, 0x06, 0x03, 0x55,
    0x1D, 0x23, 0x04, 0x18, 0x30, 0x16, 0x80, 0x14, 0x62, 0xAC, 0x43, 0x45,
    0x15, 0xFE, 0xAF, 0x90, 0x1B, 0x52, 0x46, 0x46, 0x00, 0x88, 0xFC, 0x81,
    0x76, 0x56, 0xE2, 0x04, 0x30, 0x0F, 0x06, 0x03, 0x55, 0x1D, 0x13, 0x01,
    0x01, 0xFF, 0x04, 0x05, 0x30, 0x03, 0x01, 0x01, 0xFF, 0x30, 0x0D, 0x06,
    0x09, 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0B, 0x05, 0x00,
    0x03, 0x82, 0x01, 0x01, 0x00, 0x70, 0x23, 0x05, 0xBE, 0x72, 0x2C, 0xFD,
    0x1B, 0x39, 0x92, 0x83, 0xE0, 0xA2, 0x8E, 0xA9, 0x2E, 0x1F, 0x16, 0x3A,
    0x5B, 0x19, 0xCE, 0x25, 0x25, 0x7A, 0xB9, 0xB3, 0xD8, 0x9A, 0x49, 0x10,
    0x14, 0x76, 0x18, 0xFF, 0x5A, 0x10, 0xF4, 0x22, 0x75, 0xE9, 0x33, 0x85,
    0xF9, 0x21, 0x2E, 0xE0, 0xDB, 0x72, 0xF1, 0x4F, 0xA8, 0xF8, 0x0D, 0xB4,
    0xD3, 0x32, 0x47, 0x5B, 0xA5, 0x2A, 0xE9, 0x13, 0x7A, 0xE5, 0x87, 0xB5,
    0x61, 0x88, 0xED, 0x53, 0xB3, 0xE1, 0x13, 0x82, 0xE2, 0x28, 0xD7, 0x38,
    0x58, 0x03, 0x83, 0xB9, 0xDF, 0xB1, 0x00, 0x72, 0x65, 0xEB, 0xFC, 0x0F,
    0xF1, 0xFB, 0xC8, 0xD0, 0xAB, 0x24, 0x6D, 0x96, 0x4B, 0xD7, 0x2E, 0x30,
    0x25, 0x7D, 0xC4, 0x18, 0x33, 0x15, 0x58, 0x75, 0x9E, 0x8F, 0xB2, 0xFF,
    0xC5, 0x0D, 0x00, 0xBE, 0x25, 0xD1, 0x64, 0x9E, 0x4B, 0x08, 0x22, 0x2D,
    0x26, 0x33, 0x1E, 0xB4, 0xC2, 0xB7, 0x46, 0x32, 0xC1, 0x00, 0x6D, 0x29,
    0xFB, 0x5D, 0x98, 0x76, 0x4D, 0xCC, 0x00, 0xD4, 0x0B, 0x95, 0x64, 0xAC,
    0xA0, 0x87, 0xBB, 0xBB, 0x44, 0x74, 0xDD, 0x59, 0x1B, 0x85, 0x87, 0x10,
    0xCF, 0xB8, 0x25, 0x21, 0x00, 0xD7, 0xF0, 0x67, 0x8E, 0xA4, 0x3B, 0x98,
    0x5B, 0x30, 0x78, 0xA7, 0x35, 0x06, 0x1B, 0x3F, 0x6F, 0xBE, 0xCE, 0xB5,
    0x6D, 0x96, 0xE4, 0x34, 0x42, 0xFE, 0xF8, 0x8A, 0xF3, 0xDA, 0x25, 0x38,
    0xAE, 0x60, 0x3C, 0x79, 0x7E, 0xB8, 0xBF, 0xB6, 0xB9, 0x0E, 0x57, 0xC5,
    0x65, 0xB7, 0x3A, 0x4E, 0x3D, 0x8A, 0xB9, 0xE0, 0x27, 0x38, 0xCB, 0x80,
    0x61, 0xD8, 0xAC, 0x8E, 0xF1, 0x94, 0xEC, 0xCA, 0x7F, 0x89, 0xA8, 0x62,
    0x3E, 0x28, 0x73, 0xA1, 0xE6, 0xDF, 0x77, 0xCC, 0x00, 0x0D, 0xFA, 0x45,
    0xFF, 0x33, 0x74, 0x56, 0x56, 0x93, 0x28, 0x6B, 0x25,
};
static constexpr size_t towerServerCertLen = sizeof(towerServerCert);

static const uint8_t towerServerKey[] = {
    0x30, 0x82, 0x04, 0xBD, 0x02, 0x01, 0x00, 0x30, 0x0D, 0x06, 0x09, 0x2A,
    0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x01, 0x05, 0x00, 0x04, 0x82,
    0x04, 0xA7, 0x30, 0x82, 0x04, 0xA3, 0x02, 0x01, 0x00, 0x02, 0x82, 0x01,
    0x01, 0x00, 0xD8, 0x5C, 0x99, 0x7A, 0x7F, 0xE4, 0x39, 0xED, 0x69, 0x82,
    0x41, 0xA3, 0xD3, 0xE2, 0xA6, 0xB4, 0xE8, 0x2E, 0x9E, 0xBA, 0x0D, 0x78,
    0xD9, 0xD7, 0xE3, 0x12, 0x7E, 0xD1, 0x59, 0xE4, 0xCD, 0x55, 0x67, 0xC8,
    0x4E, 0x05, 0x52, 0x88, 0xEF, 0x40, 0xC0, 0x5B, 0x13, 0xFB, 0x72, 0xCA,
    0xCE, 0xF8, 0x95, 0xD0, 0xEC, 0xC2, 0xDE, 0xEA, 0x54, 0xFF, 0x8E, 0x70,
    0x7A, 0x50, 0xDD, 0x91, 0xC6, 0xAE, 0xDB, 0xEC, 0x5B, 0x7B, 0xA9, 0xDC,
    0xC1, 0x7D, 0xA6, 0x20, 0x6A, 0xA0, 0x61, 0xD8, 0x39, 0xC1, 0x20, 0xF7,
    0x3B, 0x15, 0x92, 0xA9, 0x5D, 0x97, 0x4D, 0x92, 0x4C, 0x8F, 0xD2, 0xF7,
    0xD1, 0x50, 0xA7, 0x47, 0x88, 0xB6, 0x3C, 0xE6, 0xA4, 0xF8, 0x33, 0xDF,
    0xD5, 0xC1, 0x29, 0xD7, 0xA2, 0x2B, 0xD1, 0xB4, 0x4D, 0x38, 0xEF, 0x22,
    0x2C, 0xC1, 0x1B, 0xF3, 0x0B, 0x83, 0x31, 0xC1, 0xD1, 0x61, 0x94, 0xFD,
    0xC9, 0x95, 0x47, 0x88, 0x9D, 0x2D, 0x11, 0xEA, 0x8F, 0xC1, 0xE3, 0x21,
    0xA5, 0x8F, 0xDC, 0xCA, 0x28, 0x67, 0xCA, 0xD8, 0xF4, 0xCC, 0x08, 0xB1,
    0x95, 0x18, 0xB8, 0xD5, 0xFF, 0xD8, 0xC4, 0x19, 0xCB, 0x47, 0x91, 0x19,
    0xC7, 0x09, 0xD7, 0xB7, 0xEA, 0xB7, 0xF4, 0xFE, 0xAE, 0x79, 0xC8, 0xF2,
    0xE9, 0x4F, 0x5A, 0xC5, 0x1E, 0x4B, 0x28, 0x6F, 0x86, 0xF9, 0xB3, 0x07,
    0xB3, 0x23, 0x8F, 0xD9, 0x8E, 0x0B, 0xA3, 0x2E, 0x60, 0x16, 0x3F, 0xA1,
    0x99, 0xEC, 0xD2, 0xAB, 0xDF, 0xD8, 0xBC, 0x50, 0x24, 0x44, 0x5B, 0xCF,
    0xB8, 0xF5, 0xA7, 0xC6, 0x8F, 0xC1, 0xE0, 0x84, 0xB4, 0x86, 0xC5, 0x76,
    0xF3, 0x1A, 0xC2, 0x9B, 0xD1, 0x2C, 0xF7, 0x6B, 0xC6, 0xF5, 0x0B, 0x80,
    0x60, 0x2C, 0x8E, 0x9B, 0xAC, 0x10, 0x9C, 0x19, 0x31, 0xAD, 0x8C, 0x4B,
    0x9F, 0x66, 0x1F, 0x9B, 0xA4, 0xA7, 0x02, 0x03, 0x01, 0x00, 0x01, 0x02,
    0x82, 0x01, 0x00, 0x1B, 0x3D, 0xC1, 0x77, 0x3A, 0x7E, 0x06, 0x4B, 0x1D,
    0x93, 0x30, 0x67, 0x8B, 0xA8, 0x88, 0x5B, 0xD3, 0xB5, 0xF6, 0xF7, 0x2E,
    0xF6, 0x0D, 0xDB, 0x90, 0x34, 0x06, 0x72, 0x9E, 0x72, 0x5F, 0xE6, 0x06,
    0x6C, 0xA2, 0x62, 0x2A, 0x2B, 0xA2, 0x90, 0x11, 0x08, 0x06, 0xA2, 0x8C,
    0xA7, 0xFB, 0x5A, 0x32, 0x26, 0xBD, 0x80, 0xA5, 0xA7, 0x74, 0x6F, 0x3E,
    0xC4, 0x6B, 0xAA, 0x1D, 0xD3, 0x9A, 0x63, 0xEE, 0xBD, 0xBA, 0x20, 0xFE,
    0x58, 0x94, 0xA6, 0x18, 0xD2, 0x11, 0x0A, 0xC3, 0x77, 0x01, 0x82, 0x8E,
    0xFF, 0x81, 0xD9, 0x6B, 0xFF, 0x56, 0x10, 0xD4, 0x4B, 0xFC, 0xC6, 0xC9,
    0x05, 0xB9, 0xBD, 0x81, 0x6A, 0x50, 0xCC, 0xBD, 0x2B, 0x3F, 0x0F, 0x1F,
    0x1C, 0xEA, 0x21, 0x69, 0x7E, 0xC4, 0x64, 0xE7, 0x00, 0xE0, 0x0E, 0x30,
    0x91, 0xA9, 0x77, 0xE0, 0xE8, 0x7F, 0x85, 0x13, 0xB1, 0x37, 0x06, 0xEA,
    0x80, 0xB1, 0x6F, 0x3F, 0x28, 0xC5, 0xBF, 0xEE, 0xD9, 0xC7, 0x3C, 0xA6,
    0x8A, 0x2F, 0x0C, 0x99, 0x45, 0xD8, 0xDE, 0xB9, 0x62, 0x79, 0x88, 0x75,
    0xA5, 0xE0, 0xD4, 0x74, 0x64, 0xA9, 0xDA, 0x53, 0xE7, 0xD8, 0x21, 0xA4,
    0x29, 0xD7, 0xDE, 0x43, 0x62, 0x65, 0xBF, 0x7B, 0x33, 0xE0, 0x6B, 0x3A,
    0xF0, 0xDA, 0xD2, 0x78, 0x33, 0x28, 0xB5, 0x73, 0xA8, 0x0A, 0x05, 0x4D,
    0x30, 0x7A, 0x32, 0xE3, 0x3A, 0x8B, 0x9C, 0x14, 0xD0, 0xD9, 0x14, 0xDF,
    0x1D, 0x37, 0x88, 0xC5, 0x4A, 0x5B, 0x78, 0x5D, 0xC7, 0x9F, 0xBE, 0x31,
    0x58, 0xF8, 0x1A, 0x5A, 0x83, 0x66, 0xBB, 0x01, 0x34, 0xE8, 0x2D, 0x16,
    0xEE, 0x7B, 0x54, 0x47, 0x6B, 0x36, 0xE5, 0xD6, 0xA1, 0x76, 0x97, 0xBD,
    0xCC, 0xD1, 0xEC, 0xC5, 0x96, 0x31, 0xCF, 0x3E, 0x63, 0x82, 0x8A, 0x31,
    0x12, 0xEE, 0xD1, 0x14, 0xAE, 0x06, 0x09, 0x02, 0x81, 0x81, 0x00, 0xEF,
    0xBA, 0xF2, 0xF4, 0x29, 0x93, 0x5F, 0xBB, 0x8E, 0xF5, 0x04, 0xE6, 0x48,
    0x68, 0x7B, 0x0E, 0x8E, 0x9A, 0x66, 0x73, 0xEB, 0x0B, 0xDF, 0xF7, 0xC6,
    0xA0, 0x99, 0xD8, 0xED, 0xCE, 0xAE, 0xB7, 0x1D, 0x24, 0xC7, 0x2A, 0xB6,
    0x4A, 0x40, 0x69, 0x7D, 0xD1, 0x70, 0x7F, 0x9B, 0xB6, 0x02, 0x68, 0x5D,
    0x9C, 0xE4, 0xBD, 0x34, 0x98, 0x18, 0xDD, 0x91, 0x65, 0x2B, 0x7E, 0x56,
    0x02, 0x29, 0x03, 0x5E, 0x10, 0x1C, 0x3E, 0xFA, 0xA5, 0x72, 0xD5, 0x57,
    0xE1, 0xB2, 0x2D, 0x68, 0xCD, 0x91, 0x76, 0xAE, 0x93, 0x0B, 0x42, 0x53,
    0xD1, 0xFD, 0x8D, 0xBC, 0xAD, 0x4E, 0x40, 0x37, 0xBC, 0x62, 0xC4, 0x3C,
    0xF6, 0x17, 0xA1, 0xF0, 0x5C, 0x2D, 0x85, 0xFD, 0x2A, 0xF1, 0x9C, 0x7E,
    0xD2, 0x18, 0xB2, 0x6B, 0xD8, 0x63, 0x30, 0xDF, 0x7B, 0x52, 0x84, 0x47,
    0x25, 0x46, 0x50, 0x0C, 0xCC, 0x7D, 0xAF, 0x02, 0x81, 0x81, 0x00, 0xE7,
    0x0B, 0xA5, 0xC0, 0x7A, 0xE4, 0x49, 0xB1, 0x17, 0xEE, 0xDA, 0x97, 0xEA,
    0x5E, 0x66, 0x8F, 0x61, 0x70, 0x64, 0xA0, 0xD4, 0x2D, 0x1A, 0xF1, 0x6A,
    0x67, 0x46, 0xF8, 0x56, 0x1B, 0xC5, 0x22, 0x08, 0x2E, 0xDC, 0x43, 0x11,
    0x66, 0x26, 0x4E, 0x97, 0xE5, 0xEA, 0x35, 0x17, 0xBB, 0xB1, 0x3A, 0xF7,
    0x35, 0x43, 0x5E, 0xC9, 0x80, 0x4F, 0x4B, 0x5B, 0xC4, 0xA3, 0xB2, 0x5D,
    0x13, 0x35, 0x9A, 0x6F, 0x14, 0x04, 0x6E, 0xFF, 0x48, 0x32, 0x6E, 0x85,
    0x5E, 0x20, 0x5E, 0x3B, 0xF6, 0xA3, 0x0E, 0xD2, 0x7F, 0x53, 0xAE, 0x66,
    0xC4, 0x36, 0xBF, 0xFE, 0x67, 0x52, 0x66, 0xFE, 0xDC, 0xF8, 0x4C, 0xE6,
    0x5D, 0xC2, 0xA4, 0xE6, 0x4E, 0x65, 0xAD, 0xC9, 0x5D, 0x52, 0x96, 0x0B,
    0x32, 0x8B, 0xBE, 0x77, 0x9D, 0xC7, 0x70, 0xE5, 0x20, 0x84, 0xCF, 0xA6,
    0xDF, 0xA5, 0x6C, 0x07, 0x04, 0x3E, 0x89, 0x02, 0x81, 0x80, 0x29, 0x5D,
    0x2C, 0x86, 0x8C, 0x95, 0xED, 0x32, 0xC3, 0x9B, 0xEB, 0x58, 0x80, 0xAD,
    0xE6, 0x6D, 0xC0, 0x95, 0x4B, 0x90, 0x3C, 0xC2, 0x33, 0xC6, 0xE0, 0xF2,
    0xDD, 0x18, 0xDD, 0x0F, 0x88, 0x7D, 0xF7, 0xFD, 0x5C, 0x90, 0x36, 0x1B,
    0xE1, 0xB9, 0x52, 0x08, 0x4D, 0x4C, 0xF7, 0x65, 0x14, 0x4D, 0x45, 0xB9,
    0xC8, 0x8E, 0x0D, 0x01, 0x21, 0x69, 0x39, 0xA9, 0x27, 0x34, 0x09, 0x4B,
    0x1E, 0x20, 0x82, 0x9E, 0x6D, 0x01, 0x40, 0xE6, 0x43, 0x46, 0x24, 0x7F,
    0xC0, 0xEA, 0xAC, 0xE6, 0xAB, 0x6E, 0xBA, 0xF8, 0x8C, 0x3C, 0xC9, 0x91,
    0xB6, 0x1A, 0x3A, 0xAF, 0xFC, 0x8C, 0x80, 0x11, 0x75, 0x49, 0x3E, 0xEB,
    0x87, 0x70, 0x5D, 0xB4, 0xC9, 0xF6, 0x10, 0x94, 0xD4, 0x53, 0x98, 0x5E,
    0x4F, 0xFC, 0x99, 0x37, 0x21, 0x06, 0x51, 0xC9, 0x49, 0x97, 0xA1, 0x5F,
    0x01, 0x1E, 0xD6, 0xD6, 0x81, 0xE9, 0x02, 0x81, 0x81, 0x00, 0x87, 0x7E,
    0x14, 0x21, 0x11, 0xB0, 0x88, 0xEA, 0xBA, 0xEF, 0x4E, 0xEF, 0xE1, 0xF8,
    0xA4, 0x4A, 0x97, 0x48, 0xD3, 0x2A, 0x61, 0xE3, 0x65, 0xB6, 0x87, 0xC0,
    0xB3, 0x24, 0xF5, 0x52, 0x69, 0xC3, 0xF0, 0x6A, 0x92, 0xAF, 0x1E, 0x27,
    0xFA, 0x75, 0x02, 0xAD, 0x49, 0x31, 0x03, 0x8F, 0x05, 0x7B, 0x5F, 0xF7,
    0xB3, 0x5F, 0x85, 0xE9, 0xA2, 0x16, 0xBE, 0x65, 0x4D, 0xDE, 0x4E, 0xA8,
    0xF2, 0x39, 0x73, 0xC4, 0x98, 0x69, 0x03, 0x7A, 0x32, 0x61, 0x10, 0x03,
    0x48, 0x16, 0x1B, 0x32, 0x23, 0x23, 0x91, 0x1C, 0x2C, 0x55, 0xCD, 0x5C,
    0x6A, 0x03, 0x23, 0xCD, 0x31, 0xCC, 0xC6, 0xCF, 0x8D, 0x29, 0x83, 0xBB,
    0x1E, 0x67, 0x97, 0xCC, 0x07, 0xE2, 0xE7, 0x80, 0xBB, 0xEA, 0xD3, 0xFC,
    0x3B, 0x69, 0x62, 0x3A, 0x7B, 0xF8, 0x5F, 0xD6, 0x37, 0x2C, 0x93, 0x5E,
    0xFA, 0x62, 0xA4, 0xA6, 0xBF, 0x89, 0x02, 0x81, 0x80, 0x0E, 0x74, 0x02,
    0xA5, 0x31, 0x7A, 0xF2, 0xE2, 0xE6, 0x5D, 0x2D, 0xFE, 0xC6, 0x4F, 0x2A,
    0x4F, 0xA8, 0x71, 0xA3, 0x45, 0x5E, 0x4B, 0xE4, 0xC8, 0x43, 0x68, 0x7A,
    0xC6, 0xD6, 0xC1, 0x12, 0xE0, 0xBD, 0x11, 0x37, 0x2E, 0x56, 0xB2, 0xBE,
    0x9C, 0xA5, 0xAB, 0xCF, 0x71, 0x21, 0x99, 0xB8, 0x72, 0x10, 0xB7, 0x77,
    0x49, 0xDF, 0x7E, 0x98, 0x61, 0x87, 0x31, 0x7D, 0x2C, 0xB9, 0xAC, 0x51,
    0x78, 0x88, 0x0C, 0xB0, 0x61, 0x4A, 0xA6, 0xDC, 0x4D, 0x6A, 0x32, 0xEA,
    0x4E, 0xDF, 0x3B, 0x09, 0x08, 0x73, 0x48, 0xAE, 0x2C, 0xE7, 0x0B, 0x06,
    0xD4, 0xD6, 0x43, 0x5F, 0x8D, 0x1B, 0x18, 0x96, 0x77, 0xAC, 0x96, 0x95,
    0xFB, 0x27, 0x14, 0xAB, 0xAD, 0xE7, 0xB0, 0x16, 0xF0, 0xDA, 0xAD, 0x2F,
    0x69, 0x3D, 0x27, 0x93, 0x2E, 0xD2, 0xE6, 0xD4, 0xAA, 0x3A, 0x4C, 0x32,
    0x5F, 0xDC, 0xA5, 0xDB, 0x03,
};
static constexpr size_t towerServerKeyLen = sizeof(towerServerKey);


static bool normalizeCallsign(const char* input, char* output) {
  size_t outLen = 0;
  for (size_t i = 0; input[i] != '\0'; i++) {
    const char c = input[i];
    if (isspace(static_cast<unsigned char>(c))) continue;
    if (!isalnum(static_cast<unsigned char>(c))) return false;
    if (outLen >= AX25_CALLSIGN_LEN) return false;
    output[outLen++] = toupper(static_cast<unsigned char>(c));
  }
  if (outLen == 0) return false;
  output[outLen] = '\0';
  return true;
}

static void copyText(char* destination, size_t destinationSize, const char* source) {
  strncpy(destination, source, destinationSize - 1);
  destination[destinationSize - 1] = '\0';
}

static void copySourceIdentityForMode() {
  copyText(sourceCallsign, sizeof(sourceCallsign),
           (regulatoryMode == REG_MODE_HAM) ? licensedCallsign : ismNodeId);
}

static void resetConfigurationDefaults() {
  // Six AX.25 characters: I + three eFuse hex digits + two subnet digits.
  // This is an initial identity only; later subnet edits never rename the node.
  const uint64_t chipId = ESP.getEfuseMac() & 0xFFFULL;
  snprintf(ismNodeId, sizeof(ismNodeId), "I%03llX%02u",
           static_cast<unsigned long long>(chipId),
           static_cast<unsigned>(wifiSubnet % 100));
  licensedCallsign[0] = '\0';
  copyText(destCallsign, sizeof(destCallsign), "CQ");
  copyText(testMessage, sizeof(testMessage), "STAGE7 USB KISS BENCH TEST");
  hamFrequencyHz = DEFAULT_FREQUENCY_HZ;
  activeFrequencyHz = ISM_FIXED_FREQUENCY_HZ;
  antennaGainDbiX10 = 20;
  afcEnabled = false;
  csmaRssiThresholdDbm = -105;
  csmaHangTimeMs = 100;
  csmaRuntimeOverride = false;
  regulatoryMode = REG_MODE_ISM;
  compressionAllowed = true;
  encryptionAllowed = true;
  copySourceIdentityForMode();
}

static bool saveConfiguration() {
  if (!preferencesReady) return false;
  preferences.putUInt("ver", CONFIG_VERSION);
  preferences.putString("ism_id", ismNodeId);
  preferences.putString("ham_call", licensedCallsign);
  preferences.putString("dst", destCallsign);
  preferences.putString("msg", testMessage);
  preferences.putUInt("ham_frq", hamFrequencyHz);
  preferences.putUChar("reg_mode", regulatoryMode);
  preferences.putShort("ant_db10", antennaGainDbiX10);
  preferences.putBool("afc", afcEnabled);
  preferences.putShort("cca_dbm", csmaRssiThresholdDbm);
  preferences.putUShort("cca_hold", csmaHangTimeMs);
  preferences.putUChar("subnet", wifiSubnet);
  // ISM frequency is fixed in firmware and is never stored. Transform
  // permissions remain session-scoped; they are not NVS settings.
  return true;
}

static void loadConfiguration() {
  resetConfigurationDefaults();
  preferencesReady = preferences.begin("aprin5", false);
  if (!preferencesReady) {
    console.println(F("NVS unavailable: using safe volatile ISM defaults"));
    return;
  }

  bool persistMigratedConfiguration = false;
  if (preferences.getUInt("ver", 0) == CONFIG_VERSION) {
    String value = preferences.getString("ism_id", "");
    char candidate[AX25_CALLSIGN_LEN + 1];
    if (normalizeCallsign(value.c_str(), candidate)) {
      copyText(ismNodeId, sizeof(ismNodeId), candidate);
    }

    value = preferences.getString("ham_call", "");
    if (value.length() > 0 && normalizeCallsign(value.c_str(), candidate)) {
      copyText(licensedCallsign, sizeof(licensedCallsign), candidate);
    }

    value = preferences.getString("dst", "CQ");
    if (normalizeCallsign(value.c_str(), candidate)) {
      copyText(destCallsign, sizeof(destCallsign), candidate);
    }

    value = preferences.getString("msg", testMessage);
    if (value.length() > 0 && value.length() <= LEGACY_AX25_MAX_INFO_LEN) {
      copyText(testMessage, sizeof(testMessage), value.c_str());
    }

    const uint8_t storedMode =
        preferences.getUChar("reg_mode", PERSISTED_MODE_ISM);
    const uint32_t storedHamFrequency =
        preferences.getUInt("ham_frq", DEFAULT_FREQUENCY_HZ);
    if (storedHamFrequency >= HAM_MIN_HZ && storedHamFrequency <= HAM_MAX_HZ) {
      hamFrequencyHz = storedHamFrequency;
    } else if (storedMode == PERSISTED_MODE_HAM && licensedCallsign[0] != '\0') {
      hamFrequencyHz = DEFAULT_FREQUENCY_HZ;
      console.println(F("WARNING: saved ham frequency invalid; HAM kept, forced to 434.500 MHz"));
      console.println(F("Use /freq 430.000-440.000 to select a legal HAM frequency"));
    }
    if (storedMode == PERSISTED_MODE_HAM && licensedCallsign[0] != '\0') {
      regulatoryMode = REG_MODE_HAM;
    } else if (storedMode == PERSISTED_MODE_HAM) {
      console.println(F("WARNING: persisted HAM mode has no valid callsign; falling back to ISM"));
      regulatoryMode = REG_MODE_ISM;
      persistMigratedConfiguration = true;
    } else if (storedMode != PERSISTED_MODE_ISM) {
      console.println(F("WARNING: invalid persisted regulatory mode; falling back to ISM"));
      regulatoryMode = REG_MODE_ISM;
      persistMigratedConfiguration = true;
    } else {
      regulatoryMode = REG_MODE_ISM;
    }

    if (preferences.isKey("ism_frq")) {
      preferences.remove("ism_frq");
      persistMigratedConfiguration = true;
      console.println(F("Legacy ism_frq removed; ISM is fixed at 434.500 MHz"));
    }

    const int16_t storedGain = preferences.getShort("ant_db10", 20);
    if (storedGain >= -100 && storedGain <= 120) antennaGainDbiX10 = storedGain;
    afcEnabled = preferences.getBool("afc", false);
    const int16_t storedCcaThreshold = preferences.getShort("cca_dbm", -105);
    if (storedCcaThreshold >= -120 && storedCcaThreshold <= -40) {
      csmaRssiThresholdDbm = storedCcaThreshold;
    }
    const uint16_t storedCcaHang = preferences.getUShort("cca_hold", 100);
    if (storedCcaHang <= 2000) csmaHangTimeMs = storedCcaHang;
    wifiSubnet = preferences.getUChar("subnet", static_cast<uint8_t>(TOWER_SUBNET));
  }

  if (regulatoryMode == REG_MODE_HAM) {
    activeFrequencyHz = hamFrequencyHz;
    compressionAllowed = false;
    encryptionAllowed = false;
    snprintf(lastPolicyAlert, sizeof(lastPolicyAlert),
             "BOOT: HAM profile restored; compression=PROHIBITED encryption=PROHIBITED");
  } else {
    // Unlicensed ISM-only state never carries a usable saved licence.
    licensedCallsign[0] = '\0';
    activeFrequencyHz = ISM_FIXED_FREQUENCY_HZ;
    compressionAllowed = true;
    encryptionAllowed = true;
    snprintf(lastPolicyAlert, sizeof(lastPolicyAlert),
             "BOOT: ISM compression and encryption permission ON; no transform implemented");
  }
  copySourceIdentityForMode();
  if (!saveConfiguration()) {
    console.println(F("Warning: unable to persist safe configuration defaults"));
  } else if (persistMigratedConfiguration) {
    console.println(F("Migrated configuration persisted to NVS"));
  }
}

static bool frequencyAllowed(uint8_t mode, uint32_t frequencyHz) {
  if (mode == REG_MODE_ISM) {
    // Operator-facing ISM frequency is a single fixed channel.
    return frequencyHz == ISM_FIXED_FREQUENCY_HZ;
  }
  if (mode == REG_MODE_HAM) {
    return frequencyHz >= HAM_MIN_HZ && frequencyHz <= HAM_MAX_HZ;
  }
  return false;
}

// Accept the actual synth readback, which may differ from the requested Hz by
// a fraction of one 61.035 Hz step.
static bool programmedFrequencyAllowed(uint8_t mode, uint32_t frequencyHz) {
  if (frequencyAllowed(mode, frequencyHz)) return true;
  if (mode == REG_MODE_ISM) {
    return frequencyHz >= ISM_BAND_MIN_HZ && frequencyHz <= ISM_BAND_MAX_HZ;
  }
  return frequencyHz >= HAM_MIN_HZ && frequencyHz <= HAM_MAX_HZ;
}

static int16_t profileConductedLimitDbmX10() {
  if (regulatoryMode == REG_MODE_ISM) {
    return ISM_MAX_ERP_DBM_X10 - antennaGainDbiX10;
  }
  return HAM_MODULE_MAX_DBM_X10;
}

static int8_t effectiveTxPowerDbm() {
  // With all valid Stage 5 configurations this resolves to exactly -2 dBm.
  // Keep the min() as a second independent policy barrier for later stages.
  const int16_t benchLimitX10 = static_cast<int16_t>(RADIO_BENCH_POWER_DBM) * 10;
  const int16_t limitedX10 = min(profileConductedLimitDbmX10(), benchLimitX10);
  return static_cast<int8_t>(limitedX10 / 10);
}

static bool regulatoryConfigurationValid() {
  if (regulatoryMode != REG_MODE_ISM && regulatoryMode != REG_MODE_HAM) return false;
  if (!frequencyAllowed(regulatoryMode, activeFrequencyHz)) return false;
  if (regulatoryMode == REG_MODE_ISM &&
      (activeFrequencyHz < ISM_BAND_MIN_HZ || activeFrequencyHz > ISM_BAND_MAX_HZ)) {
    return false;
  }

  char normalized[AX25_CALLSIGN_LEN + 1];
  if (!normalizeCallsign(sourceCallsign, normalized)) return false;
  if (strcmp(normalized, sourceCallsign) != 0) return false;

  if (regulatoryMode == REG_MODE_HAM) {
    if (licensedCallsign[0] == '\0') return false;
    if (strcmp(sourceCallsign, licensedCallsign) != 0) return false;
  } else {
    // f2/g3 has no duty-cycle requirement; bandwidth and e.r.p. still apply.
    if (CONSERVATIVE_MODULATION_BW_HZ > ISM_MAX_OCCUPIED_BW_HZ) return false;
    if (profileConductedLimitDbmX10() < static_cast<int16_t>(RADIO_BENCH_POWER_DBM) * 10) {
      return false;  // The RFM69HCW cannot go below its -2 dBm minimum in this path.
    }
    if (effectiveTxPowerDbm() * 10 + antennaGainDbiX10 > ISM_MAX_ERP_DBM_X10) {
      return false;
    }
  }

  return effectiveTxPowerDbm() == RADIO_BENCH_POWER_DBM;
}

static uint32_t readProgrammedFrequencyHz() {
  const uint32_t frf =
      (static_cast<uint32_t>(readRadioRegister(REG_FRF_MSB)) << 16) |
      (static_cast<uint32_t>(readRadioRegister(REG_FRF_MID)) << 8) |
      readRadioRegister(REG_FRF_LSB);
  // 61.03515625 Hz is exactly 15625/256 Hz; avoid float rounding loss at
  // 434-440 MHz by computing in 64-bit integer arithmetic.
  return static_cast<uint32_t>(
      (static_cast<uint64_t>(frf) * 15625ULL + 128ULL) / 256ULL);
}

static bool verifyBenchPowerRegisters() {
  const uint8_t paLevel = readRadioRegister(REG_PA_LEVEL);
  const uint8_t testPa1 = readRadioRegister(REG_TEST_PA1);
  const uint8_t testPa2 = readRadioRegister(REG_TEST_PA2);
  return paLevel == BENCH_PA_LEVEL_EXPECTED &&
         testPa1 == BENCH_TEST_PA1_NORMAL &&
         testPa2 == BENCH_TEST_PA2_NORMAL;
}

static bool applyActiveRadioPolicy(bool txEntry) {
  if (!regulatoryConfigurationValid()) {
    if (txEntry) txPolicyRejections++;
    console.println(F("REGULATORY GATE: invalid active configuration"));
    return false;
  }

  // RFM69 frequency steps are 61.03515625 Hz, so the FRF readback can be a few
  // Hz from the requested frequency. Verify it is within 128 Hz of the active
  // frequency and still inside the active domain.
  int16_t state = radio.setFrequency(activeFrequencyHz);
  if (state != RADIOLIB_ERR_NONE) {
    if (txEntry) txRegisterFaults++;
    printRadioState(F("REGULATORY GATE: setFrequency failed: "), state);
    return false;
  }

  state = radio.setOutputPower(effectiveTxPowerDbm(), true);
  if (state != RADIOLIB_ERR_NONE) {
    if (txEntry) txRegisterFaults++;
    printRadioState(F("REGULATORY GATE: setOutputPower failed: "), state);
    return false;
  }

  const uint32_t programmedHz = readProgrammedFrequencyHz();
  const uint32_t frequencyError = (programmedHz > activeFrequencyHz)
      ? (programmedHz - activeFrequencyHz) : (activeFrequencyHz - programmedHz);
  if (frequencyError > 128UL ||
      !programmedFrequencyAllowed(regulatoryMode, programmedHz) ||
      !verifyBenchPowerRegisters()) {
    if (txEntry) txRegisterFaults++;
    console.println(F("REGULATORY GATE: RFM69 readback mismatch; TX inhibited"));
    console.print(F("Requested / programmed Hz: "));
    console.print(activeFrequencyHz); console.print(F(" / ")); console.println(programmedHz);
    console.print(F("PaLevel / TestPA1 / TestPA2: 0x"));
    console.print(readRadioRegister(REG_PA_LEVEL), HEX);
    console.print(F(" / 0x")); console.print(readRadioRegister(REG_TEST_PA1), HEX);
    console.print(F(" / 0x")); console.println(readRadioRegister(REG_TEST_PA2), HEX);
    return false;
  }

  return true;
}

static void encodeCallsign(const char* callsign, uint8_t ssid, bool lastAddress,
                           uint8_t* output, size_t* outputLength) {
  for (uint8_t i = 0; i < AX25_CALLSIGN_LEN; i++) {
    char c = ' ';
    if (i < strlen(callsign)) c = callsign[i];
    output[i] = static_cast<uint8_t>(c) << 1;
  }
  output[AX25_CALLSIGN_LEN] =
      AX25_SSID_RESERVED | ((ssid & 0x0F) << 1) |
      (lastAddress ? AX25_SSID_EXT_END : 0);
  *outputLength = AX25_CALLSIGN_LEN + 1;
}

static void clearTxBitstream() {
  memset(txBitstream, 0, sizeof(txBitstream));
  txBitLength = 0;
}

static bool appendTxBit(uint8_t bit) {
  if (txBitLength >= TX_BITSTREAM_MAX_BITS) return false;
  const size_t byteIndex = txBitLength / 8;
  const uint8_t bitMask = 0x80 >> (txBitLength % 8);
  if (bit) {
    txBitstream[byteIndex] |= bitMask;
  } else {
    txBitstream[byteIndex] &= ~bitMask;
  }
  txBitLength = txBitLength + 1;
  return true;
}

static bool appendTxByteLsbFirst(uint8_t value) {
  for (uint8_t shift = 0; shift < 8; shift++) {
    if (!appendTxBit((value >> shift) & 0x01)) return false;
  }
  return true;
}

static bool appendTxFlag() {
  return appendTxByteLsbFirst(AX25_FLAG);
}

static IRAM_ATTR uint8_t getTxBit(size_t bitIndex) {
  return (txBitstream[bitIndex / 8] >> (7 - (bitIndex % 8))) & 0x01;
}

static void setTxBit(size_t bitIndex, uint8_t bit) {
  const uint8_t bitMask = 0x80 >> (bitIndex % 8);
  if (bit) {
    txBitstream[bitIndex / 8] |= bitMask;
  } else {
    txBitstream[bitIndex / 8] &= ~bitMask;
  }
}

// Validate the address/control boundary of a complete AX.25 frame. The length
// passed here excludes FCS. All AX.25 frame types are allowed, not only UI.
static bool parseAx25Layout(const uint8_t* data, size_t length, size_t* controlOffset) {
  if (data == nullptr || controlOffset == nullptr ||
      length < AX25_MIN_FRAME_NO_FCS_BYTES || length > AX25_MAX_FRAME_NO_FCS_BYTES) {
    return false;
  }

  size_t pos = 0;
  uint8_t addressCount = 0;
  bool endOfAddresses = false;
  while ((pos + 7) <= length && addressCount < AX25_MAX_ADDRESS_COUNT) {
    endOfAddresses = (data[pos + 6] & 0x01) != 0;
    pos += 7;
    addressCount++;
    if (endOfAddresses) break;
  }

  if (!endOfAddresses || addressCount < 2 || pos >= length) return false;

  const uint8_t control = data[pos];
  const bool hasPid = ((control & 0x01) == 0) || (control == AX25_CONTROL_UI);
  const size_t infoStart = pos + 1 + (hasPid ? 1 : 0);
  if (infoStart > length || (length - infoStart) > AX25_MAX_INFO_LEN) return false;

  *controlOffset = pos;
  return true;
}

static bool ax25InformationLength(const uint8_t* data, size_t length, size_t* infoLength) {
  size_t controlOffset = 0;
  if (infoLength == nullptr || !parseAx25Layout(data, length, &controlOffset)) return false;
  const uint8_t control = data[controlOffset];
  const bool hasPid = ((control & 0x01) == 0) || (control == AX25_CONTROL_UI);
  const size_t infoStart = controlOffset + 1 + (hasPid ? 1 : 0);
  *infoLength = length - infoStart;
  return true;
}

static bool decodeDiagnosticCallsign(const uint8_t* address, char* output) {
  size_t outputLength = 0;
  bool paddingStarted = false;
  for (size_t i = 0; i < AX25_CALLSIGN_LEN; i++) {
    const char c = static_cast<char>((address[i] >> 1) & 0x7F);
    if (c == ' ') {
      paddingStarted = true;
      continue;
    }
    if (paddingStarted || !isalnum(static_cast<unsigned char>(c))) return false;
    output[outputLength++] = c;
  }
  if (outputLength == 0) return false;
  output[outputLength] = '\0';
  return true;
}

static bool kissSourceIdentityMatches(const uint8_t* data, size_t length) {
  size_t controlOffset = 0;
  if (!parseAx25Layout(data, length, &controlOffset)) return false;

  char decoded[AX25_CALLSIGN_LEN + 1];
  size_t decodedLength = 0;
  bool paddingStarted = false;
  for (size_t i = 0; i < AX25_CALLSIGN_LEN; i++) {
    const char c = static_cast<char>((data[7 + i] >> 1) & 0x7F);
    if (c == ' ') {
      paddingStarted = true;
      continue;
    }
    if (paddingStarted || !isalnum(static_cast<unsigned char>(c))) return false;
    decoded[decodedLength++] = c;
  }
  if (decodedLength == 0) return false;
  decoded[decodedLength] = '\0';
  return strcmp(decoded, sourceCallsign) == 0;
}

static bool encodeAx25FrameWithFcs(const uint8_t* frame, size_t frameLength) {
  if (frameLength < AX25_MIN_FRAME_BYTES || frameLength > AX25_FRAME_MAX_BYTES) {
    return false;
  }

  clearTxBitstream();
  for (size_t i = 0; i < preambleFlagBytes; i++) {
    if (!appendTxFlag()) return false;
  }

  uint8_t consecutiveOnes = 0;
  for (size_t i = 0; i < frameLength; i++) {
    for (uint8_t shift = 0; shift < 8; shift++) {
      const uint8_t bit = (frame[i] >> shift) & 0x01;
      if (!appendTxBit(bit)) return false;
      if (bit) {
        consecutiveOnes++;
        if (consecutiveOnes == 5) {
          if (!appendTxBit(0)) return false;
          consecutiveOnes = 0;
        }
      } else {
        consecutiveOnes = 0;
      }
    }
  }

  for (size_t i = 0; i < trailingFlagBytes; i++) {
    if (!appendTxFlag()) return false;
  }

  // HDLC NRZI: data 0 toggles the output level, data 1 keeps it.
  uint8_t nrziLevel = 0;
  for (size_t i = 0; i < txBitLength; i++) {
    if (getTxBit(i) == 0) nrziLevel ^= 0x01;
    setTxBit(i, nrziLevel);
  }

  // Scramble the complete NRZI stream, including preamble and flags.
  uint32_t lfsr = G3RUH_SCRAMBLER_INIT;
  for (size_t i = 0; i < txBitLength; i++) {
    const uint8_t feedback = parity32(lfsr & G3RUH_SCRAMBLER_POLY);
    const uint8_t scrambledBit = feedback ^ getTxBit(i);
    lfsr = (lfsr << 1) | scrambledBit;
    setTxBit(i, scrambledBit);
  }

  return true;
}

// KISS host frames contain the complete AX.25 frame but deliberately omit FCS.
static bool buildG3ruhBitstreamFromAx25(const uint8_t* ax25Frame, size_t frameLength) {
  if (frameLength < AX25_MIN_FRAME_NO_FCS_BYTES ||
      frameLength > AX25_MAX_FRAME_NO_FCS_BYTES) {
    return false;
  }

  uint8_t frame[AX25_FRAME_MAX_BYTES];
  memcpy(frame, ax25Frame, frameLength);
  const uint16_t fcs = ax25FcsCcitt(frame, frameLength);
  frame[frameLength++] = fcs & 0xFF;
  frame[frameLength++] = (fcs >> 8) & 0xFF;
  return encodeAx25FrameWithFcs(frame, frameLength);
}

// Console compatibility path: construct the V5-style UI frame, then use the
// same FCS and G3RUH encoder as host-supplied KISS frames.
static bool buildG3ruhBitstream(const char* srcCall, const char* dstCall,
                                const uint8_t* info, size_t infoLength) {
  if (infoLength == 0 || infoLength > AX25_MAX_INFO_LEN) return false;

  uint8_t frame[AX25_MAX_FRAME_NO_FCS_BYTES];
  size_t frameLength = 0;
  size_t addressLength = 0;

  encodeCallsign(dstCall, 0, false, frame + frameLength, &addressLength);
  frameLength += addressLength;
  encodeCallsign(srcCall, 0, true, frame + frameLength, &addressLength);
  frameLength += addressLength;

  frame[frameLength++] = AX25_CONTROL_UI;
  frame[frameLength++] = AX25_PID_NO_LAYER_3;
  memcpy(frame + frameLength, info, infoLength);
  frameLength += infoLength;

  return buildG3ruhBitstreamFromAx25(frame, frameLength);
}

// -----------------------------------------------------------------------------
// Interrupt-driven recovered-bit input and HDLC frame assembly
// -----------------------------------------------------------------------------

static constexpr uint16_t BIT_RING_SIZE = 4096;
static constexpr uint16_t BIT_RING_MASK = BIT_RING_SIZE - 1;
static volatile uint8_t bitRing[BIT_RING_SIZE];
static volatile uint16_t bitHead = 0;
static volatile uint16_t bitTail = 0;
static volatile bool receiverRunning = false;
static volatile bool streamDiscontinuous = false;

static volatile uint32_t dclkEdges = 0;
static volatile uint32_t bitsQueued = 0;
static volatile uint32_t bitsDropped = 0;

static uint32_t descramblerLfsr = 0;
static uint8_t previousNrziLevel = 0;
static bool havePreviousNrziLevel = false;

static uint8_t rxFrame[RX_FRAME_MAX_BYTES];
static size_t rxFrameLength = 0;
static uint8_t rxByte = 0;
static uint8_t rxByteBits = 0;
static uint8_t hdlcWindow = 0;
static uint8_t rawDelayCount = 0;
static uint8_t consecutiveOnes = 0;
static bool insideFrame = false;
static bool candidateStarted = false;
static bool frameOverflow = false;
static bool showHex = false;
static bool showRejections = false;

// V6A3 local diagnostics. These are session-only and never change NVS or the
// saved console destination. /listen defaults on to preserve V6A2 behavior.
static bool listenEnabled = true;
static uint32_t consoleBinaryLinesRejected = 0;
static uint32_t consoleOverlongLinesRejected = 0;
static uint32_t diagnosticPingsSent = 0;
static uint32_t diagnosticPongsReceived = 0;
static uint32_t diagnosticPingTimeouts = 0;
static uint32_t diagnosticAutoPongsDropped = 0;

static constexpr uint32_t DIAGNOSTIC_PING_WINDOW_MS = 15000UL;
static uint32_t nextDiagnosticPingSequence = 0;
static bool diagnosticPingPending = false;
static bool diagnosticPingBroadcast = false;
static uint32_t diagnosticPingSequence = 0;
static uint32_t diagnosticPingStartedAt = 0;
static uint32_t diagnosticPingReplyCount = 0;
static char diagnosticPingTarget[AX25_CALLSIGN_LEN + 1] = "";

static constexpr size_t AUTO_PONG_QUEUE_DEPTH = 4;
static char autoPongDestinations[AUTO_PONG_QUEUE_DEPTH][AX25_CALLSIGN_LEN + 1];
static uint32_t autoPongSequences[AUTO_PONG_QUEUE_DEPTH];
static uint32_t autoPongNotBeforeMs[AUTO_PONG_QUEUE_DEPTH];
static size_t autoPongHead = 0;
static size_t autoPongTail = 0;
static size_t autoPongCount = 0;

// =============================================================================
// MODULE 07 — TARGETED LINK STRESS STATE
// An explicit destination is mandatory for every sender run.
// =============================================================================

static constexpr size_t STRESS_HEADER_BYTES = 16;
static constexpr uint32_t STRESS_INTERFRAME_GAP_MS = 50;
static bool stressActive = false;
static bool stressUnlimited = false;
static bool stressStopRequested = false;
static bool stressTxInFlight = false;
static uint32_t stressRunId = 0;
static uint32_t stressNextSequence = 1;
static uint32_t stressRequestedFrames = 0;
static uint32_t stressStartedFrames = 0;
static uint32_t stressCompletedFrames = 0;
static uint32_t stressStartFailures = 0;
static uint32_t stressStartedAtMs = 0;
static uint32_t stressCompletedAtMs = 0;
static uint32_t stressNextTxAtMs = 0;
static uint64_t stressCompletedPayloadBytes = 0;
static uint16_t stressPayloadLength = 0;
static char stressTarget[AX25_CALLSIGN_LEN + 1] = "";

static bool stressRxHaveRun = false;
static uint16_t stressRxRunId = 0;
static char stressRxSource[AX25_CALLSIGN_LEN + 1] = "";
static uint32_t stressRxExpectedSequence = 1;
static uint32_t stressRxReceived = 0;
static uint32_t stressRxGaps = 0;
static uint32_t stressRxDuplicates = 0;
static uint32_t stressRxOutOfOrder = 0;
static uint32_t stressRxPayloadErrors = 0;
static uint64_t stressRxPayloadBytes = 0;
static uint32_t stressRxStartedAtMs = 0;
static uint32_t stressRxLastAtMs = 0;
static float stressRxLastRssi = 0.0f;
static uint32_t stressRxWindowSequences[256] = {0};

static uint32_t hdlcBitsProcessed = 0;
static uint32_t flagsSeen = 0;
static uint32_t frameCandidates = 0;
static uint32_t rxFramesCompleted = 0;
static uint32_t framesFcsGood = 0;
static uint32_t framesFcsBad = 0;
static uint32_t framesTooShort = 0;
static uint32_t framesTooLong = 0;
static uint32_t framesUnaligned = 0;
static uint32_t framesAborted = 0;
static uint32_t ax25FramesDecoded = 0;
static uint32_t streamDiscontinuities = 0;

// The RFM69 updates DATA on DCLK falling edges; sample it on rising edges.
void IRAM_ATTR onDirectClockRising() {
  if (!receiverRunning) return;

  dclkEdges = dclkEdges + 1;
  const uint8_t wireBit = digitalRead(PIN_RADIO_DIO2) ? 1 : 0;

  const uint8_t feedback = parity32(descramblerLfsr & G3RUH_SCRAMBLER_POLY);
  const uint8_t nrziLevel = wireBit ^ feedback;
  descramblerLfsr = (descramblerLfsr << 1) | wireBit;

  if (!havePreviousNrziLevel) {
    previousNrziLevel = nrziLevel;
    havePreviousNrziLevel = true;
    return;
  }

  const uint8_t hdlcBit = (nrziLevel == previousNrziLevel) ? 1 : 0;
  previousNrziLevel = nrziLevel;

  const uint16_t nextHead = (bitHead + 1) & BIT_RING_MASK;
  if (nextHead == bitTail) {
    bitsDropped = bitsDropped + 1;
    streamDiscontinuous = true;
    return;
  }

  bitRing[bitHead] = hdlcBit;
  bitHead = nextHead;
  bitsQueued = bitsQueued + 1;
}

// The RFM69 samples TX DATA on DCLK rising edges; change it on falling edges.
void IRAM_ATTR onDirectClockFalling() {
  if (!txBusy) return;

  const size_t nextBit = txBitIndex + 1;
  if (nextBit >= txBitLength) {
    txBusy = false;
    txDone = true;
    return;
  }

  txBitIndex = nextBit;
  digitalWrite(PIN_RADIO_DIO2, getTxBit(nextBit) ? HIGH : LOW);
}

static void clearFrameAssembly() {
  rxFrameLength = 0;
  rxByte = 0;
  rxByteBits = 0;
  consecutiveOnes = 0;
  candidateStarted = false;
  frameOverflow = false;
}

static void resetHdlcDecoder() {
  hdlcWindow = 0;
  rawDelayCount = 0;
  insideFrame = false;
  clearFrameAssembly();
}

static void resetBitInputPath() {
  noInterrupts();
  bitHead = 0;
  bitTail = 0;
  descramblerLfsr = 0;
  previousNrziLevel = 0;
  havePreviousNrziLevel = false;
  streamDiscontinuous = false;
  interrupts();
  resetHdlcDecoder();
}

static void printHexDump(const uint8_t* data, size_t length) {
  for (size_t i = 0; i < length; i++) {
    if ((i % 16) == 0) {
      if (i != 0) console.println();
      console.print(F("  "));
    }
    if (data[i] < 0x10) console.print('0');
    console.print(data[i], HEX);
    console.print(' ');
  }
  console.println();
}

static void printAx25Address(const uint8_t* address) {
  for (uint8_t i = 0; i < 6; i++) {
    const char c = static_cast<char>((address[i] >> 1) & 0x7F);
    if (c != ' ') {
      console.print(isprint(static_cast<unsigned char>(c)) ? c : '?');
    }
  }

  const uint8_t ssid = (address[6] >> 1) & 0x0F;
  if (ssid != 0) {
    console.print('-');
    console.print(ssid);
  }
  if (address[6] & 0x80) console.print('*');
}

static bool printAx25Frame(const uint8_t* data, size_t length) {
  if (length < AX25_MIN_FRAME_BYTES) return false;

  const size_t fcsStart = length - 2;
  size_t pos = 0;
  uint8_t addressCount = 0;
  bool endOfAddresses = false;

  while ((pos + 7) <= fcsStart && addressCount < 10) {
    endOfAddresses = (data[pos + 6] & 0x01) != 0;
    pos += 7;
    addressCount++;
    if (endOfAddresses) break;
  }

  if (!endOfAddresses || addressCount < 2 || pos >= fcsStart) {
    console.println(F("  AX.25 address/control layout not recognized"));
    return false;
  }

  console.print(F("  "));
  printAx25Address(data + 7);
  console.print(F(" > "));
  printAx25Address(data);

  for (uint8_t i = 2; i < addressCount; i++) {
    console.print((i == 2) ? F(" via ") : F(","));
    printAx25Address(data + (i * 7));
  }
  console.println();

  const uint8_t control = data[pos++];
  console.print(F("  Control=0x"));
  if (control < 0x10) console.print('0');
  console.print(control, HEX);

  size_t infoStart = pos;
  if (control == AX25_CONTROL_UI && pos < fcsStart) {
    const uint8_t pid = data[pos++];
    console.print(F(" UI, PID=0x"));
    if (pid < 0x10) console.print('0');
    console.print(pid, HEX);
    infoStart = pos;
  }

  const size_t infoLength = (infoStart <= fcsStart) ? (fcsStart - infoStart) : 0;
  console.print(F(", info="));
  console.print(infoLength);
  console.println(F(" bytes"));

  if (infoLength > 0) {
    console.print(F("  Text: "));
    for (size_t i = infoStart; i < fcsStart; i++) {
      const uint8_t c = data[i];
      console.print((c >= 32 && c <= 126) ? static_cast<char>(c) : '.');
    }
    console.println();
  }

  return true;
}

static size_t encodeKissDataFrame(const uint8_t* data, size_t length, uint8_t* output) {
  size_t out = 0;
  output[out++] = KISS_FEND;
  output[out++] = KISS_CMD_DATA;
  for (size_t i = 0; i < length; i++) {
    const uint8_t value = data[i];
    if (value == KISS_FEND || value == KISS_FESC) {
      output[out++] = KISS_FESC;
      output[out++] = (value == KISS_FEND) ? KISS_TFEND : KISS_TFESC;
    } else {
      output[out++] = value;
    }
  }
  output[out++] = KISS_FEND;
  return out;
}

static bool queueBleKissFrame(const uint8_t* encoded, size_t length) {
  if (!bleKissReady || !bleKissConnected || encoded == nullptr || length == 0) return false;
  const uint16_t used = (bleKissTxHead - bleKissTxTail) & BLE_KISS_TX_RING_MASK;
  const uint16_t available = BLE_KISS_TX_RING_SIZE - 1 - used;
  if (length > available) {
    bleKissTxDropped++;
    console.println(F("BLE KISS notify queue full; received RF frame cannot be delivered to browser"));
    return false;
  }
  for (size_t i = 0; i < length; i++) {
    bleKissTxRing[bleKissTxHead] = encoded[i];
    bleKissTxHead = (bleKissTxHead + 1) & BLE_KISS_TX_RING_MASK;
  }
  return true;
}

static void serviceBleKissNotifications() {
  if (!bleKissReady || !bleKissConnected || bleKissNotifyCharacteristic == nullptr ||
      bleKissTxHead == bleKissTxTail ||
      millis() - bleKissLastNotifyMs < 2) {
    return;
  }

  uint16_t payloadLimit = bleKissMtu > 3 ? bleKissMtu - 3 : 20;
  if (payloadLimit > 244) payloadLimit = 244;
  uint8_t payload[244];
  uint16_t length = 0;
  while (length < payloadLimit && bleKissTxTail != bleKissTxHead) {
    payload[length++] = bleKissTxRing[bleKissTxTail];
    bleKissTxTail = (bleKissTxTail + 1) & BLE_KISS_TX_RING_MASK;
  }
  bleKissNotifyCharacteristic->setValue(payload, length);
  bleKissNotifyCharacteristic->notify();
  bleKissLastNotifyMs = millis();
  console.print(F("BLE KISS RF RX forwarded to browser: "));
  console.print(length);
  console.println(F(" notification bytes; notify queued"));
}

static bool writeKissFrameToTcp(uint8_t index, const uint8_t* encoded, size_t length) {
  TcpKissSlot& slot = tcpSlots[index];
  if (slot.service == TCP_SERVICE_NONE || !slot.client.connected()) return false;
  if (slot.client.availableForWrite() < static_cast<int>(length)) {
    tcpSlowClientDisconnects++;
    closeTcpSlot(index, F("TCP send buffer full; client closed before KISS framing"));
    return false;
  }
  const size_t written = slot.client.write(encoded, length);
  if (written == length) return true;
  tcpSlowClientDisconnects++;
  closeTcpSlot(index, F("slow or broken KISS client; partial frame discarded"));
  return false;
}

static void broadcastAx25Kiss(const uint8_t* data, size_t length,
                              uint8_t excludeOrigin = ORIGIN_RF, uint8_t excludeSlot = 0) {
  size_t infoLength = 0;
  if (!ax25InformationLength(data, length, &infoLength) ||
      infoLength > LEGACY_AX25_MAX_INFO_LEN) {
    // Extended RNS payloads never enter the legacy USB/port-8001 services.
    kissFramesDropped++;
    return;
  }
  uint8_t encoded[(2 * AX25_MAX_FRAME_NO_FCS_BYTES) + 3];
  const size_t encodedLength = encodeKissDataFrame(data, length, encoded);
  if (usbKissActive && excludeOrigin != ORIGIN_USB) {
    Serial.write(encoded, encodedLength);
    if (excludeOrigin == ORIGIN_RF) kissRxFramesDelivered++;
  }
  for (uint8_t i = 0; i < TCP_KISS_CAPACITY; i++) {
    if (tcpSlots[i].service != TCP_SERVICE_LEGACY) continue;
    if (excludeOrigin == ORIGIN_LEGACY_TCP && excludeSlot == i) continue;
    if (writeKissFrameToTcp(i, encoded, encodedLength) && excludeOrigin == ORIGIN_RF) {
      kissRxFramesDelivered++;
    }
  }
  if (excludeOrigin != ORIGIN_BLE && queueBleKissFrame(encoded, encodedLength) &&
      excludeOrigin == ORIGIN_RF) {
    kissRxFramesDelivered++;
  }
}

// MODULE 05 — RETICULUM CLIENT FANOUT
static void broadcastRnsKiss(const uint8_t* data, size_t length,
                             int excludeSlot = -1, bool localDelivery = false) {
  uint8_t encoded[(2 * RNS_MAX_INFO_LEN) + 3];
  const size_t encodedLength = encodeKissDataFrame(data, length, encoded);
  for (uint8_t i = 0; i < TCP_KISS_CAPACITY; i++) {
    if (tcpSlots[i].service != TCP_SERVICE_RNS || i == excludeSlot) continue;
    if (writeKissFrameToTcp(i, encoded, encodedLength)) {
      if (localDelivery) rnsLocalDeliveries++;
      else rnsRxDeliveries++;
    }
  }
}

// MODULE 03 — KISS USB OUTPUT (continued)
static void sendKissDataFrame(const uint8_t* data, size_t length) {
  broadcastAx25Kiss(data, length);
}

static void printReceivedFrameConsole() {
  const float rssi = radio.getRSSI();
  console.print(F("RX #"));
  console.print(framesFcsGood);
  console.print(F(" FCS OK, RSSI="));
  console.print(rssi, 1);
  console.print(F(" dBm, frame="));
  console.print(rxFrameLength);
  console.println(F(" bytes (including FCS)"));
  printAx25Frame(rxFrame, rxFrameLength);
}

static bool decodeDiagnosticUi(const uint8_t* data, size_t length,
                               char* source, char* destination,
                               const uint8_t** info, size_t* infoLength) {
  size_t controlOffset = 0;
  if (!parseAx25Layout(data, length, &controlOffset) ||
      data[controlOffset] != AX25_CONTROL_UI ||
      controlOffset + 2 > length || data[controlOffset + 1] != AX25_PID_NO_LAYER_3) {
    return false;
  }
  if (!decodeDiagnosticCallsign(data + 7, source) ||
      !decodeDiagnosticCallsign(data, destination)) {
    return false;
  }
  *info = data + controlOffset + 2;
  *infoLength = length - controlOffset - 2;
  return true;
}

static bool parseDiagnosticSequence(const uint8_t* info, size_t infoLength,
                                    const char* prefix, uint32_t* sequence) {
  const size_t prefixLength = 5;  // "PING " or "PONG ".
  if (infoLength <= prefixLength || infoLength > prefixLength + 10 ||
      memcmp(info, prefix, prefixLength) != 0) {
    return false;
  }
  uint32_t value = 0;
  for (size_t i = prefixLength; i < infoLength; i++) {
    const uint8_t c = info[i];
    if (c < '0' || c > '9') return false;
    const uint8_t digit = c - '0';
    if (value > (999999999UL - digit) / 10UL) return false;
    value = value * 10UL + digit;
  }
  if (value == 0) return false;
  *sequence = value;
  return true;
}

static void queueAutomaticPong(const char* destination, uint32_t sequence, bool broadcast) {
  if (autoPongCount >= AUTO_PONG_QUEUE_DEPTH) {
    diagnosticAutoPongsDropped++;
    console.println(F("Automatic PONG queue full; reply dropped"));
    return;
  }
  copyText(autoPongDestinations[autoPongHead], sizeof(autoPongDestinations[autoPongHead]), destination);
  autoPongSequences[autoPongHead] = sequence;
  autoPongNotBeforeMs[autoPongHead] = millis() + (broadcast ? (esp_random() % 1200UL) : 0UL);
  autoPongHead = (autoPongHead + 1) % AUTO_PONG_QUEUE_DEPTH;
  autoPongCount++;
  console.print(F("PONG ")); console.print(sequence);
  console.print(F(" queued for ")); console.println(destination);
}

// Returns true for an exact legacy ASCII PING/PONG UI payload. Automatic PONG
// runs only in console mode; a KISS host remains solely responsible for replies.
static bool processDiagnosticFrame(const uint8_t* data, size_t length) {
  if (stressActive) return false;
  char source[AX25_CALLSIGN_LEN + 1];
  char destination[AX25_CALLSIGN_LEN + 1];
  const uint8_t* info = nullptr;
  size_t infoLength = 0;
  if (!decodeDiagnosticUi(data, length, source, destination, &info, &infoLength)) return false;

  uint32_t sequence = 0;
  if (parseDiagnosticSequence(info, infoLength, "PING ", &sequence)) {
    if (!listenEnabled) {
      console.print(F("PING ")); console.print(sequence);
      console.print(F(" from ")); console.print(source);
      console.print(F(" to ")); console.println(destination);
    }
    const bool addressedHere = strcmp(destination, sourceCallsign) == 0 ||
                               strcmp(destination, "CQ") == 0;
    if (addressedHere && strcmp(source, sourceCallsign) != 0) {
      queueAutomaticPong(source, sequence, strcmp(destination, "CQ") == 0);
    }
    return true;
  }

  if (parseDiagnosticSequence(info, infoLength, "PONG ", &sequence)) {
    const bool sourceMatches = diagnosticPingBroadcast ||
                               strcmp(source, diagnosticPingTarget) == 0;
    const bool destinationMatches = strcmp(destination, sourceCallsign) == 0;
    if (diagnosticPingPending && sequence == diagnosticPingSequence &&
        sourceMatches && destinationMatches) {
      const uint32_t rttMs = millis() - diagnosticPingStartedAt;
      diagnosticPingReplyCount++;
      diagnosticPongsReceived++;
      console.print(F("PONG ")); console.print(sequence);
      console.print(F(" from ")); console.print(source);
      console.print(F(", RTT=")); console.print(rttMs); console.println(F(" ms"));
      if (!diagnosticPingBroadcast) diagnosticPingPending = false;
    } else if (!listenEnabled) {
      console.print(F("Unmatched PONG ")); console.print(sequence);
      console.print(F(" from ")); console.println(source);
    }
    return true;
  }
  return false;
}

// =============================================================================
// MODULE 07 — TARGETED STRESS RECEIVER
// Only STR1 frames addressed to this node's active source identity are counted.
// =============================================================================
static uint8_t stressExpectedPayloadByte(uint16_t runId, uint32_t sequence, size_t offset) {
  uint32_t state = (static_cast<uint32_t>(runId) << 16) ^ sequence ^
                   (0x9E3779B9UL * static_cast<uint32_t>(offset + 1));
  if (state == 0) state = 0xA5A55A5AUL;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state & 0xFF;
}

static void resetStressReceiverRun(uint16_t runId, const char* source, uint32_t now) {
  stressRxHaveRun = true;
  stressRxRunId = runId;
  copyText(stressRxSource, sizeof(stressRxSource), source);
  stressRxExpectedSequence = 1;
  stressRxReceived = 0;
  stressRxGaps = 0;
  stressRxDuplicates = 0;
  stressRxOutOfOrder = 0;
  stressRxPayloadErrors = 0;
  stressRxPayloadBytes = 0;
  stressRxStartedAtMs = now;
  stressRxLastAtMs = now;
  memset(stressRxWindowSequences, 0, sizeof(stressRxWindowSequences));
}

static bool processStressFrame(const uint8_t* data, size_t length) {
  char source[AX25_CALLSIGN_LEN + 1];
  char destination[AX25_CALLSIGN_LEN + 1];
  const uint8_t* info = nullptr;
  size_t infoLength = 0;
  if (!decodeDiagnosticUi(data, length, source, destination, &info, &infoLength) ||
      infoLength < STRESS_HEADER_BYTES || infoLength > LEGACY_AX25_MAX_INFO_LEN ||
      memcmp(info, "STR1", 4) != 0 || info[7] != STRESS_HEADER_BYTES ||
      info[14] != 0xA5 || info[15] != 0x5A) {
    return false;
  }

  const uint16_t runId = info[4] | (static_cast<uint16_t>(info[5]) << 8);
  const uint32_t sequence = static_cast<uint32_t>(info[8]) |
      (static_cast<uint32_t>(info[9]) << 8) |
      (static_cast<uint32_t>(info[10]) << 16) |
      (static_cast<uint32_t>(info[11]) << 24);
  const uint16_t declaredLength = info[12] | (static_cast<uint16_t>(info[13]) << 8);
  if (sequence == 0 || declaredLength != infoLength) return false;

  // A stress run proves a specific directed link. Do not let broadcast frames
  // or stress traffic addressed to another node reset these measurements.
  if (strcmp(destination, sourceCallsign) != 0) return false;

  const uint32_t now = millis();
  if (!stressRxHaveRun || stressRxRunId != runId || strcmp(stressRxSource, source) != 0) {
    resetStressReceiverRun(runId, source, now);
  }

  if (sequence > stressRxExpectedSequence) {
    stressRxGaps += sequence - stressRxExpectedSequence;
  } else if (sequence < stressRxExpectedSequence) {
    stressRxOutOfOrder++;
  }
  const uint8_t windowIndex = sequence & 0xFF;
  if (stressRxWindowSequences[windowIndex] == sequence) stressRxDuplicates++;
  else stressRxWindowSequences[windowIndex] = sequence;
  if (sequence >= stressRxExpectedSequence) stressRxExpectedSequence = sequence + 1;

  bool payloadValid = true;
  for (size_t i = STRESS_HEADER_BYTES; i < infoLength; i++) {
    if (info[i] != stressExpectedPayloadByte(runId, sequence, i - STRESS_HEADER_BYTES)) {
      payloadValid = false;
      break;
    }
  }
  if (!payloadValid) stressRxPayloadErrors++;
  stressRxReceived++;
  stressRxPayloadBytes += infoLength;
  stressRxLastAtMs = now;
  stressRxLastRssi = radio.getRSSI();
  return true;
}

static void finishFrameCandidate() {
  rxFramesCompleted++;

  if (frameOverflow) {
    framesTooLong++;
    if (showRejections) {
      console.print(F("RX rejected #"));
      console.print(rxFramesCompleted);
      console.print(F(": frame exceeded "));
      console.print(RX_FRAME_MAX_BYTES);
      console.println(F("-byte capture buffer"));
    }
    return;
  }

  if (rxByteBits != 0) {
    framesUnaligned++;
    if (showRejections) {
      console.print(F("RX rejected #"));
      console.print(rxFramesCompleted);
      console.print(F(": non-byte-aligned frame, residual bits="));
      console.println(rxByteBits);
    }
    return;
  }

  if (rxFrameLength < AX25_MIN_FRAME_BYTES) {
    framesTooShort++;
    if (showRejections) {
      console.print(F("RX rejected #"));
      console.print(rxFramesCompleted);
      console.print(F(": too short, bytes="));
      console.println(rxFrameLength);
    }
    return;
  }

  const size_t fcsStart = rxFrameLength - 2;
  const uint16_t calculatedFcs = ax25FcsCcitt(rxFrame, fcsStart);
  const uint16_t receivedFcs = rxFrame[fcsStart] |
      (static_cast<uint16_t>(rxFrame[fcsStart + 1]) << 8);

  if (calculatedFcs != receivedFcs) {
    framesFcsBad++;
    if (showRejections) {
      console.print(F("RX rejected #"));
      console.print(rxFramesCompleted);
      console.print(F(": bad FCS, calculated=0x"));
      console.print(calculatedFcs, HEX);
      console.print(F(", received=0x"));
      console.println(receivedFcs, HEX);
      if (showHex) printHexDump(rxFrame, rxFrameLength);
    }
    return;
  }

  framesFcsGood++;
  const size_t fcsLength = rxFrameLength - 2;
  processStressFrame(rxFrame, fcsLength);

  if (kissAnyActive()) {
    size_t controlOffset = 0;
    if (parseAx25Layout(rxFrame, fcsLength, &controlOffset)) {
      ax25FramesDecoded++;
      sendKissDataFrame(rxFrame, fcsLength);
      char source[AX25_CALLSIGN_LEN + 1];
      char destination[AX25_CALLSIGN_LEN + 1];
      const uint8_t* info = nullptr;
      size_t infoLength = 0;
      if (decodeDiagnosticUi(rxFrame, fcsLength, source, destination, &info, &infoLength) &&
          infoLength > 0 && infoLength <= RNS_MAX_INFO_LEN) {
        rnsRxFramesReceived++;
        broadcastRnsKiss(info, infoLength);
      }
      // TCP carries binary only; the independent USB console may monitor it.
      if (listenEnabled && activeTcpClients() > 0) printReceivedFrameConsole();
    } else {
      kissFramesDropped++;
    }
    return;
  }

  size_t controlOffset = 0;
  if (parseAx25Layout(rxFrame, fcsLength, &controlOffset)) ax25FramesDecoded++;
  if (listenEnabled) printReceivedFrameConsole();
  processDiagnosticFrame(rxFrame, fcsLength);
  if (showHex && listenEnabled) printHexDump(rxFrame, rxFrameLength);
}

static void onHdlcFlag() {
  flagsSeen++;
  if (insideFrame && candidateStarted) finishFrameCandidate();
  clearFrameAssembly();
  insideFrame = true;
  hdlcWindow = 0;
  rawDelayCount = 0;
}

static void appendCompletedByte(uint8_t value) {
  if (rxFrameLength < RX_FRAME_MAX_BYTES) {
    rxFrame[rxFrameLength++] = value;
  } else {
    frameOverflow = true;
  }
}

static void processFrameDataBit(uint8_t bit) {
  if (!insideFrame) return;

  if (consecutiveOnes >= 5) {
    if (bit == 0) {
      consecutiveOnes = 0;
      return;  // Stuffed zero.
    }

    consecutiveOnes++;
    if (consecutiveOnes >= 7) {
      framesAborted++;
      insideFrame = false;
      clearFrameAssembly();
    }
    return;
  }

  if (!candidateStarted) {
    candidateStarted = true;
    frameCandidates++;
  }

  consecutiveOnes = bit ? (consecutiveOnes + 1) : 0;
  rxByte |= (bit ? 1 : 0) << rxByteBits;
  rxByteBits++;

  if (rxByteBits == 8) {
    appendCompletedByte(rxByte);
    rxByte = 0;
    rxByteBits = 0;
  }
}

static void processDecodedHdlcBit(uint8_t bit) {
  hdlcBitsProcessed++;
  hdlcWindow = (hdlcWindow >> 1) | (bit ? 0x80 : 0x00);

  // Flag recognition runs eight bits ahead of delayed frame assembly.
  if (hdlcWindow == AX25_FLAG) {
    onHdlcFlag();
    return;
  }

  if (rawDelayCount < 8) rawDelayCount++;
  if (rawDelayCount == 8) processFrameDataBit(hdlcWindow & 0x01);
}

// -----------------------------------------------------------------------------
// Half-duplex radio turnaround
// -----------------------------------------------------------------------------

static uint32_t txStartedAt = 0;
static uint32_t txTimeouts = 0;
static constexpr uint32_t TX_WATCHDOG_MS = 8000;  // Covers maximum KISS TXDELAY + frame + TXTail.

// Arduino-ESP32 logs an error if detachInterrupt() is called before the GPIO
// ISR service has been installed by the first attachInterrupt(). Track DIO1
// explicitly so initial setup and nested turnaround paths never do that.
static bool dio1InterruptAttached = false;

static void detachDio1Interrupt() {
  if (!dio1InterruptAttached) return;
  detachInterrupt(digitalPinToInterrupt(PIN_RADIO_DIO1));
  dio1InterruptAttached = false;
}

static void applyAfcSetting() {
  writeRadioRegister(REG_AFC_FEI, afcEnabled ? 0x0C : 0x00);
}

static bool startReceiver() {
  if (txBusy) return false;

  linkState = LINK_STARTING;
  receiverRunning = false;
  detachDio1Interrupt();
  resetBitInputPath();

  pinMode(PIN_RADIO_DIO1, INPUT);
  pinMode(PIN_RADIO_DIO2, INPUT);

  int16_t state = radio.standby();
  if (state != RADIOLIB_ERR_NONE) {
    linkState = LINK_ERROR;
    printRadioState(F("RX standby failed: "), state);
    return false;
  }

  state = radio.packetMode();
  if (state != RADIOLIB_ERR_NONE) {
    linkState = LINK_ERROR;
    printRadioState(F("RX packetMode reset failed: "), state);
    return false;
  }

  // Reassert the active domain and the independent bench ceiling on every RX
  // restart as well as TX, so an earlier failed mode/frequency change is sticky.
  if (!applyActiveRadioPolicy(false)) {
    linkState = LINK_ERROR;
    console.println(F("Receiver halted by regulatory/radio readback gate"));
    return false;
  }

  state = radio.enableContinuousModeBitSync();
  if (state != RADIOLIB_ERR_NONE) {
    linkState = LINK_ERROR;
    printRadioState(F("enableContinuousModeBitSync failed: "), state);
    return false;
  }

  applyAfcSetting();
  state = radio.receiveDirect();
  if (state != RADIOLIB_ERR_NONE) {
    linkState = LINK_ERROR;
    printRadioState(F("receiveDirect failed: "), state);
    return false;
  }

  linkState = LINK_RX;
  receiverRunning = true;
  attachInterrupt(digitalPinToInterrupt(PIN_RADIO_DIO1), onDirectClockRising, RISING);
  dio1InterruptAttached = true;
  return true;
}

static bool stopReceiverForTx() {
  linkState = LINK_STARTING;
  receiverRunning = false;
  detachDio1Interrupt();
  resetBitInputPath();

  int16_t state = radio.standby();
  if (state != RADIOLIB_ERR_NONE) {
    linkState = LINK_ERROR;
    printRadioState(F("TX-entry standby failed: "), state);
    return false;
  }

  state = radio.packetMode();
  if (state != RADIOLIB_ERR_NONE) {
    linkState = LINK_ERROR;
    printRadioState(F("TX-entry packetMode failed: "), state);
    return false;
  }

  return true;
}

static void updateCarrierSense() {
  if (linkState != LINK_RX || !receiverRunning) return;
  const uint32_t now = millis();
  if (now - lastCcaSampleMs < CCA_SAMPLE_INTERVAL_MS) return;
  lastCcaSampleMs = now;

  carrierSenseRssiDbm = radio.getRSSI();
  if (carrierSenseRssiDbm >= static_cast<float>(csmaRssiThresholdDbm)) {
    if (carrierBusySamples < 3) carrierBusySamples++;
    if (carrierBusySamples >= 3) {
      carrierBusy = true;
      carrierBusyUntilMs = now + csmaHangTimeMs;
    }
  } else if (carrierBusy &&
             static_cast<int32_t>(now - carrierBusyUntilMs) >= 0) {
    carrierBusy = false;
    carrierBusySamples = 0;
  } else {
    carrierBusySamples = 0;
  }

  if (now - lastCarrierSenseLogMs >= 2000) {
    lastCarrierSenseLogMs = now;
    console.print(F("CSMA monitor: RSSI "));
    console.print(carrierSenseRssiDbm, 1);
    console.print(F(" dBm, threshold "));
    console.print(csmaRssiThresholdDbm);
    console.print(F(" dBm, channel "));
    console.print(carrierBusy ? F("BUSY") : F("clear"));
    console.print(F(", TX queue "));
    console.print(kissTxQueueCount);
    console.print('/');
    console.println(KISS_TX_QUEUE_DEPTH);
  }
}

static bool channelAccessReady(uint8_t persistence, uint8_t slotTimeUnits) {
  updateCarrierSense();
  if (carrierBusy) {
    csmaSlotScheduled = false;
    return false;
  }

  const uint32_t now = millis();
  if (csmaSlotScheduled &&
      static_cast<int32_t>(now - nextCsmaSlotAtMs) < 0) {
    return false;
  }
  if ((esp_random() & 0xFF) <= persistence) {
    csmaSlotScheduled = false;
    return true;
  }

  const uint16_t slotMs = slotTimeUnits == 0 ? 10 : slotTimeUnits * 10U;
  nextCsmaSlotAtMs = now + slotMs;
  csmaSlotScheduled = true;
  return false;
}

static bool transmitPreparedFrame() {
  if (txBusy || linkState == LINK_TX) {
    console.println(F("TX busy"));
    return false;
  }
  if (txBitLength == 0) {
    console.println(F("No prepared frame"));
    return false;
  }
  if (!stopReceiverForTx()) return false;

  // This is the final mandatory gate before DIO2 can become an output and before
  // the RFM69 can enter TX. No profile or host command bypasses this path.
  if (!applyActiveRadioPolicy(true)) {
    pinMode(PIN_RADIO_DIO2, INPUT);
    linkState = LINK_ERROR;
    console.println(F("TX inhibited; inspect /status and use /restart after correction"));
    return false;
  }

  txDone = false;
  txBitIndex = 0;
  txStartedAt = millis();

  // DIO2 becomes an output only after the receiver has been stopped.
  pinMode(PIN_RADIO_DIO2, OUTPUT);
  digitalWrite(PIN_RADIO_DIO2, getTxBit(0) ? HIGH : LOW);
  pinMode(PIN_RADIO_DIO1, INPUT);

  linkState = LINK_TX;
  txBusy = true;
  attachInterrupt(digitalPinToInterrupt(PIN_RADIO_DIO1), onDirectClockFalling, FALLING);
  dio1InterruptAttached = true;

  const int16_t state = radio.transmitDirect();
  if (state != RADIOLIB_ERR_NONE) {
    txBusy = false;
    txDone = false;
    txStartFailures++;
    detachDio1Interrupt();
    pinMode(PIN_RADIO_DIO2, INPUT);
    linkState = LINK_ERROR;
    printRadioState(F("transmitDirect failed: "), state);
    startReceiver();
    return false;
  }

  txFramesStarted++;
  console.print(F("TX started: "));
  console.print(txBitLength);
  console.print(F(" bits ("));
  console.print((txBitLength + 7) / 8);
  console.println(F(" bytes on air)"));
  return true;
}

static bool enqueueLocalUiFrame(const char* destination, const uint8_t* info,
                                size_t infoLength);

static bool sendUiFrameTo(const char* destination, const char* message,
                          bool allowActiveKiss = false) {
  const size_t messageLength = strlen(message);
  if (messageLength == 0 || messageLength > LEGACY_AX25_MAX_INFO_LEN) {
    console.print(F("Message length must be 1.."));
    console.println(LEGACY_AX25_MAX_INFO_LEN);
    return false;
  }
  if (stressActive || (kissAnyActive() && !allowActiveKiss)) {
    console.println(F("Console radio TX is unavailable during stress or active KISS service"));
    return false;
  }
  if (txBusy || linkState == LINK_TX) {
    console.println(F("TX busy; message not queued"));
    return false;
  }
  if (!enqueueLocalUiFrame(destination,
                           reinterpret_cast<const uint8_t*>(message), messageLength)) {
    console.println(F("UI frame not queued; inspect queue/identity diagnostics"));
    return false;
  }
  txFramesQueued++;
  console.print(F("UI frame queued for CSMA: "));
  console.print(sourceCallsign);
  console.print(F(" > "));
  console.print(destination);
  console.print(F(", info="));
  console.print(messageLength);
  console.print(F(" bytes, queue "));
  console.print(kissTxQueueCount);
  console.print('/');
  console.println(KISS_TX_QUEUE_DEPTH);
  return true;
}

static bool sendUiMessage(const char* message) {
  return sendUiFrameTo(destCallsign, message);
}

static void clearDiagnosticRadioState() {
  diagnosticPingPending = false;
  diagnosticPingReplyCount = 0;
  autoPongHead = 0;
  autoPongTail = 0;
  autoPongCount = 0;
}

static void startDiagnosticPing(const char* destination, bool broadcast) {
  if (kissAnyActive()) {
    console.println(F("Console /ping is unavailable while a KISS host owns radio TX"));
    return;
  }
  if (diagnosticPingPending) {
    console.println(F("A ping is still collecting replies; wait or use /ping cancel"));
    return;
  }
  if (rejectCommandDuringTx()) return;

  nextDiagnosticPingSequence = (nextDiagnosticPingSequence % 999999999UL) + 1UL;
  char payload[24];
  snprintf(payload, sizeof(payload), "PING %lu",
           static_cast<unsigned long>(nextDiagnosticPingSequence));
  if (!sendUiFrameTo(destination, payload)) {
    console.println(F("Ping was not transmitted"));
    return;
  }

  diagnosticPingPending = true;
  diagnosticPingBroadcast = broadcast;
  diagnosticPingSequence = nextDiagnosticPingSequence;
  diagnosticPingStartedAt = millis();
  diagnosticPingReplyCount = 0;
  copyText(diagnosticPingTarget, sizeof(diagnosticPingTarget), destination);
  diagnosticPingsSent++;
  console.print(F("PING ")); console.print(diagnosticPingSequence);
  console.print(F(" queued to ")); console.print(destination);
  console.println(broadcast ? F("; collecting PONGs for 15 seconds after queued RF TX")
                            : F("; waiting up to 15 seconds for PONG after queued RF TX"));
}

static void serviceAutomaticPong() {
  if (autoPongCount == 0 || usbKissActive || activeTcpClients() > 0 || txBusy ||
      linkState != LINK_RX || !receiverRunning ||
      static_cast<int32_t>(millis() - autoPongNotBeforeMs[autoPongTail]) < 0) {
    return;
  }
  char payload[24];
  snprintf(payload, sizeof(payload), "PONG %lu",
           static_cast<unsigned long>(autoPongSequences[autoPongTail]));
  if (!sendUiFrameTo(autoPongDestinations[autoPongTail], payload, true)) {
    diagnosticAutoPongsDropped++;
  }
  autoPongTail = (autoPongTail + 1) % AUTO_PONG_QUEUE_DEPTH;
  autoPongCount--;
}

static void serviceDiagnosticPingTimer() {
  if (!diagnosticPingPending ||
      millis() - diagnosticPingStartedAt < DIAGNOSTIC_PING_WINDOW_MS) {
    return;
  }
  if (diagnosticPingBroadcast) {
    console.print(F("Broadcast PING ")); console.print(diagnosticPingSequence);
    console.print(F(" complete: ")); console.print(diagnosticPingReplyCount);
    console.println(F(" PONG(s) received"));
  } else {
    console.print(F("PING ")); console.print(diagnosticPingSequence);
    console.println(F(" timed out without a matching PONG"));
    diagnosticPingTimeouts++;
  }
  diagnosticPingPending = false;
}

// =============================================================================
// MODULE 03 — KISS QUEUE, USB MODE AND HOST-FRAME PARSER
// =============================================================================

static void clearKissTxQueue() {
  kissTxQueueHead = 0;
  kissTxQueueTail = 0;
  kissTxQueueCount = 0;
  csmaSlotScheduled = false;
  memset(kissTxQueueLength, 0, sizeof(kissTxQueueLength));
  memset(kissTxQueuePreamble, 0, sizeof(kissTxQueuePreamble));
  memset(kissTxQueueTrailing, 0, sizeof(kissTxQueueTrailing));
  memset(kissTxQueuePersistence, 0, sizeof(kissTxQueuePersistence));
  memset(kissTxQueueSlotTime, 0, sizeof(kissTxQueueSlotTime));
  memset(kissTxQueueOriginService, 0, sizeof(kissTxQueueOriginService));
  memset(kissTxQueueOriginSlot, 0, sizeof(kissTxQueueOriginSlot));
  memset(kissTxQueueOriginGeneration, 0, sizeof(kissTxQueueOriginGeneration));
}

// Compact the shared ring without disturbing any other user's queued frames.
static void purgeKissTxQueueOrigin(uint8_t origin, uint8_t originSlot,
                                   uint16_t originGeneration,
                                   bool entireService = false) {
  const uint8_t oldTail = kissTxQueueTail;
  const uint8_t oldCount = kissTxQueueCount;
  uint8_t writeSlot = oldTail;
  uint8_t kept = 0;
  for (uint8_t n = 0; n < oldCount; n++) {
    const uint8_t readSlot = (oldTail + n) % KISS_TX_QUEUE_DEPTH;
    const bool remove = kissTxQueueOriginService[readSlot] == origin &&
                        (entireService || origin == ORIGIN_USB ||
                         (kissTxQueueOriginSlot[readSlot] == originSlot &&
                          kissTxQueueOriginGeneration[readSlot] == originGeneration));
    if (remove) {
      if (origin == ORIGIN_RNS_TCP) rnsFramesDropped++;
      else kissFramesDropped++;
      continue;
    }
    if (writeSlot != readSlot) {
      memcpy(kissTxQueue[writeSlot], kissTxQueue[readSlot], kissTxQueueLength[readSlot]);
      kissTxQueueLength[writeSlot] = kissTxQueueLength[readSlot];
      kissTxQueuePreamble[writeSlot] = kissTxQueuePreamble[readSlot];
      kissTxQueueTrailing[writeSlot] = kissTxQueueTrailing[readSlot];
      kissTxQueuePersistence[writeSlot] = kissTxQueuePersistence[readSlot];
      kissTxQueueSlotTime[writeSlot] = kissTxQueueSlotTime[readSlot];
      kissTxQueueOriginService[writeSlot] = kissTxQueueOriginService[readSlot];
      kissTxQueueOriginSlot[writeSlot] = kissTxQueueOriginSlot[readSlot];
      kissTxQueueOriginGeneration[writeSlot] = kissTxQueueOriginGeneration[readSlot];
    }
    writeSlot = (writeSlot + 1) % KISS_TX_QUEUE_DEPTH;
    kept++;
  }
  kissTxQueueTail = oldTail;
  kissTxQueueHead = writeSlot;
  kissTxQueueCount = kept;
}

static void resetKissParser() {
  kissInputLength = 0;
  kissCommandByte = 0;
  kissInFrame = false;
  kissHaveCommand = false;
  kissEscaped = false;
  kissInputOverflow = false;
  kissDiscardFrame = false;
  kissPendingFrame = false;
}

static uint16_t kissTimingFlagBytes(uint8_t units) {
  return units == 0 ? 1 : static_cast<uint16_t>(units * KISS_FLAGS_PER_10MS);
}

static bool kissTxQueueCanAccept() {
  return kissTxQueueCount < KISS_TX_QUEUE_DEPTH && !stressActive;
}

static void applyKissDefaultParameters() {
  kissTxDelayUnits = 50;
  kissPersistence = KISS_DEFAULT_PERSISTENCE;
  kissSlotTimeUnits = KISS_DEFAULT_SLOTTIME_UNITS;
  kissTxTailUnits = 0;
  kissFullDuplexRequested = false;
  preambleFlagBytes = kissTimingFlagBytes(kissTxDelayUnits);
  trailingFlagBytes = kissTimingFlagBytes(kissTxTailUnits);
}

static void resetTcpSlotParser(TcpKissSlot& slot) {
  slot.inputLength = 0;
  slot.commandByte = 0;
  slot.inFrame = false;
  slot.haveCommand = false;
  slot.escaped = false;
  slot.inputOverflow = false;
  slot.pendingFrame = false;
}

static void enterUsbKissMode() {
  activeKissChannel = KISS_CHANNEL_USB;
  clearDiagnosticRadioState();
  purgeKissTxQueueOrigin(ORIGIN_USB, 0, 0);
  resetKissParser();
  applyKissDefaultParameters();
  console.println(F("Entering USB KISS on port 0; binary stream only"));
  console.println(F("Standard C0 FF C0 Return frame restores this console"));
  Serial.flush();
  delay(20);
  usbKissActive = true;
}

static void leaveUsbKissMode() {
  if (kissPendingFrame) kissFramesDropped++;
  usbKissActive = false;
  activeKissChannel = KISS_CHANNEL_NONE;
  resetKissParser();
  purgeKissTxQueueOrigin(ORIGIN_USB, 0, 0);
  preambleFlagBytes = PREAMBLE_FLAG_BYTES;
  trailingFlagBytes = TRAILING_FLAG_BYTES;
  console.println();
  console.println(F("USB KISS closed; V7 console restored"));
  console.println(F("Queued USB KISS traffic was discarded"));
}

static bool queueOriginStillConnected(uint8_t origin, uint8_t originSlot,
                                      uint16_t originGeneration) {
  if (origin == ORIGIN_LOCAL) return true;
  if (origin == ORIGIN_USB) return usbKissActive;
  if (origin == ORIGIN_BLE) {
    return bleKissConnected && originGeneration == bleKissGeneration;
  }
  if (originSlot >= TCP_KISS_CAPACITY) return false;
  TcpKissSlot& slot = tcpSlots[originSlot];
  const uint8_t expectedService = origin == ORIGIN_RNS_TCP ? TCP_SERVICE_RNS : TCP_SERVICE_LEGACY;
  return (origin == ORIGIN_LEGACY_TCP || origin == ORIGIN_RNS_TCP) &&
         slot.service == expectedService && slot.generation == originGeneration &&
         (origin != ORIGIN_RNS_TCP || slot.rnsPolicyAtConnect == rnsPolicyGeneration) &&
         slot.client.connected();
}

static bool queueAx25Frame(const uint8_t* data, size_t length,
                           uint8_t origin, uint8_t originSlot, uint16_t originGeneration,
                           uint16_t preamble, uint16_t trailing,
                           uint8_t persistence, uint8_t slotTimeUnits) {
  size_t controlOffset = 0;
  if (!parseAx25Layout(data, length, &controlOffset)) {
    if (origin == ORIGIN_RNS_TCP) rnsFramesDropped++;
    else kissFramesDropped++;
    if (origin == ORIGIN_BLE || origin == ORIGIN_LOCAL) {
      console.println(F("KISS frame rejected: invalid AX.25 layout or length"));
    }
    return false;
  }
  if (!kissSourceIdentityMatches(data, length)) {
    kissIdentityRejections++;
    if (origin == ORIGIN_RNS_TCP) rnsFramesDropped++;
    else kissFramesDropped++;
    if (origin == ORIGIN_BLE) {
      console.print(F("BLE KISS frame rejected: source callsign must match node identity "));
      console.print(sourceCallsign);
      console.print(F("; received "));
      printAx25Address(data + (AX25_CALLSIGN_LEN + 1));
      console.println();
    } else if (origin == ORIGIN_LOCAL) {
      console.println(F("Local UI frame rejected: source callsign does not match node identity"));
    }
    return false;
  }
  if (kissTxQueueCount >= KISS_TX_QUEUE_DEPTH || stressActive) {
    if (origin == ORIGIN_RNS_TCP) rnsFramesDropped++;
    else kissFramesDropped++;
    if (origin == ORIGIN_BLE || origin == ORIGIN_LOCAL) {
      console.print(F("TX frame rejected: "));
      console.println(stressActive ? F("stress test owns the radio")
                                   : F("KISS TX queue is full"));
    }
    return false;
  }

  const uint8_t slot = kissTxQueueHead;
  memcpy(kissTxQueue[slot], data, length);
  kissTxQueueLength[slot] = length;
  kissTxQueuePreamble[slot] = preamble;
  kissTxQueueTrailing[slot] = trailing;
  kissTxQueuePersistence[slot] = persistence;
  kissTxQueueSlotTime[slot] = slotTimeUnits;
  kissTxQueueOriginService[slot] = origin;
  kissTxQueueOriginSlot[slot] = originSlot;
  kissTxQueueOriginGeneration[slot] = originGeneration;
  kissTxQueueHead = (slot + 1) % KISS_TX_QUEUE_DEPTH;
  kissTxQueueCount++;
  if (origin == ORIGIN_RNS_TCP) rnsTxFramesAccepted++;
  else if (origin != ORIGIN_LOCAL) kissTxFramesAccepted++;
  return true;
}

static bool enqueueLocalUiFrame(const char* destination, const uint8_t* info,
                                size_t infoLength) {
  if (destination == nullptr || info == nullptr || infoLength == 0 ||
      infoLength > LEGACY_AX25_MAX_INFO_LEN) {
    return false;
  }
  uint8_t frame[2 * (AX25_CALLSIGN_LEN + 1) + 2 + LEGACY_AX25_MAX_INFO_LEN];
  size_t frameLength = 0;
  size_t addressLength = 0;
  encodeCallsign(destination, 0, false, frame + frameLength, &addressLength);
  frameLength += addressLength;
  encodeCallsign(sourceCallsign, 0, true, frame + frameLength, &addressLength);
  frameLength += addressLength;
  frame[frameLength++] = AX25_CONTROL_UI;
  frame[frameLength++] = AX25_PID_NO_LAYER_3;
  memcpy(frame + frameLength, info, infoLength);
  frameLength += infoLength;
  return queueAx25Frame(frame, frameLength, ORIGIN_LOCAL, 0, 0,
                        PREAMBLE_FLAG_BYTES, TRAILING_FLAG_BYTES,
                        KISS_DEFAULT_PERSISTENCE, KISS_DEFAULT_SLOTTIME_UNITS);
}

static bool enqueueKissDataFrame(const uint8_t* data, size_t length,
                                 uint8_t origin = ORIGIN_USB, uint8_t originSlot = 0) {
  size_t infoLength = 0;
  if (!ax25InformationLength(data, length, &infoLength) ||
      infoLength > LEGACY_AX25_MAX_INFO_LEN) {
    kissFramesDropped++;
    if (origin == ORIGIN_BLE) {
      console.println(F("BLE KISS frame rejected: malformed AX.25 or information field >256 bytes"));
    }
    return false;
  }

  uint8_t txDelay = kissTxDelayUnits;
  uint8_t txTail = kissTxTailUnits;
  uint8_t persistence = kissPersistence;
  uint8_t slotTimeUnits = kissSlotTimeUnits;
  uint16_t generation = 0;
  if (origin == ORIGIN_BLE) {
    txDelay = bleKissTxDelayUnits;
    txTail = bleKissTxTailUnits;
    persistence = bleKissPersistence;
    slotTimeUnits = bleKissSlotTimeUnits;
    generation = bleKissGeneration;
  }
  if (origin == ORIGIN_LEGACY_TCP) {
    if (originSlot >= TCP_KISS_CAPACITY ||
        tcpSlots[originSlot].service != TCP_SERVICE_LEGACY) {
      kissFramesDropped++;
      return false;
    }
    const TcpKissSlot& slot = tcpSlots[originSlot];
    txDelay = slot.txDelayUnits;
    txTail = slot.txTailUnits;
    persistence = slot.persistence;
    slotTimeUnits = slot.slotTimeUnits;
    generation = slot.generation;
  }
  return queueAx25Frame(data, length, origin, originSlot, generation,
                        kissTimingFlagBytes(txDelay), kissTimingFlagBytes(txTail),
                        persistence, slotTimeUnits);
}

// =============================================================================
// MODULE 05 — RETICULUM RAW-RNS <-> AX.25 ADAPTER
// Only this service wraps raw RNS packets; legacy KISS remains unchanged.
// =============================================================================
static bool enqueueRnsDataFrame(const uint8_t* info, size_t infoLength, uint8_t originSlot) {
  if (info == nullptr || infoLength == 0 || infoLength > RNS_MAX_INFO_LEN ||
      originSlot >= TCP_KISS_CAPACITY ||
      tcpSlots[originSlot].service != TCP_SERVICE_RNS ||
      tcpSlots[originSlot].rnsPolicyAtConnect != rnsPolicyGeneration) {
    rnsFramesDropped++;
    return false;
  }

  uint8_t frame[2 * (AX25_CALLSIGN_LEN + 1) + 2 + RNS_MAX_INFO_LEN];
  size_t frameLength = 0;
  size_t addressLength = 0;
  encodeCallsign(destCallsign, 0, false, frame + frameLength, &addressLength);
  frameLength += addressLength;
  encodeCallsign(sourceCallsign, 0, true, frame + frameLength, &addressLength);
  frameLength += addressLength;
  frame[frameLength++] = AX25_CONTROL_UI;
  frame[frameLength++] = AX25_PID_NO_LAYER_3;
  memcpy(frame + frameLength, info, infoLength);
  frameLength += infoLength;

  const TcpKissSlot& slot = tcpSlots[originSlot];
  return queueAx25Frame(frame, frameLength, ORIGIN_RNS_TCP, originSlot, slot.generation,
                        kissTimingFlagBytes(slot.txDelayUnits),
                        kissTimingFlagBytes(slot.txTailUnits),
                        slot.persistence, slot.slotTimeUnits);
}

static void distributeLocalAx25(const uint8_t* data, size_t length,
                                uint8_t origin, uint8_t originSlot) {
  broadcastAx25Kiss(data, length, origin, originSlot);
  char source[AX25_CALLSIGN_LEN + 1];
  char destination[AX25_CALLSIGN_LEN + 1];
  const uint8_t* info = nullptr;
  size_t infoLength = 0;
  if (decodeDiagnosticUi(data, length, source, destination, &info, &infoLength) &&
      infoLength > 0 && infoLength <= RNS_MAX_INFO_LEN) {
    broadcastRnsKiss(info, infoLength,
                     origin == ORIGIN_RNS_TCP ? static_cast<int>(originSlot) : -1, true);
  }
}

// =============================================================================
// MODULE 03 — KISS SHARED QUEUE SERVICE (continued)
// =============================================================================
static void serviceKissTxQueue() {
  if (kissTxQueueCount == 0 || stressActive || txBusy || linkState != LINK_RX ||
      !receiverRunning) {
    return;
  }

  const uint8_t queueSlot = kissTxQueueTail;
  const size_t length = kissTxQueueLength[queueSlot];
  const uint8_t origin = kissTxQueueOriginService[queueSlot];
  const uint8_t originSlot = kissTxQueueOriginSlot[queueSlot];
  const uint16_t originGeneration = kissTxQueueOriginGeneration[queueSlot];
  if (!queueOriginStillConnected(origin, originSlot, originGeneration)) {
    kissTxQueueTail = (queueSlot + 1) % KISS_TX_QUEUE_DEPTH;
    kissTxQueueCount--;
    kissTxQueueLength[queueSlot] = 0;
    if (origin == ORIGIN_RNS_TCP) rnsFramesDropped++;
    else kissFramesDropped++;
    if (origin == ORIGIN_BLE) {
      console.println(F("BLE KISS frame discarded: BLE client disconnected before TX"));
    }
    return;
  }

  if (!channelAccessReady(kissTxQueuePersistence[queueSlot],
                          kissTxQueueSlotTime[queueSlot])) {
    return;
  }

  preambleFlagBytes = kissTxQueuePreamble[queueSlot];
  trailingFlagBytes = kissTxQueueTrailing[queueSlot];
  if (!buildG3ruhBitstreamFromAx25(kissTxQueue[queueSlot], length)) {
    kissTxQueueTail = (queueSlot + 1) % KISS_TX_QUEUE_DEPTH;
    kissTxQueueCount--;
    kissTxQueueLength[queueSlot] = 0;
    if (origin == ORIGIN_RNS_TCP) rnsFramesDropped++;
    else kissFramesDropped++;
    return;
  }

  kissTxQueueTail = (queueSlot + 1) % KISS_TX_QUEUE_DEPTH;
  kissTxQueueCount--;
  txFramesQueued++;
  if (transmitPreparedFrame()) {
    if (origin != ORIGIN_RNS_TCP && origin != ORIGIN_LOCAL) kissTxFramesStarted++;
    if (origin == ORIGIN_BLE || origin == ORIGIN_LOCAL) {
      console.print(origin == ORIGIN_BLE ? F("BLE KISS RF TX started; queue remaining=")
                                         : F("Local UI RF TX started; queue remaining="));
      console.println(kissTxQueueCount);
    }
    distributeLocalAx25(kissTxQueue[queueSlot], length, origin, originSlot);
  } else {
    if (origin == ORIGIN_RNS_TCP) rnsFramesDropped++;
    else kissFramesDropped++;
    if (origin == ORIGIN_BLE || origin == ORIGIN_LOCAL) {
      console.println(F("Queued RF TX failed to start; frame was removed from queue"));
    }
  }
  kissTxQueueLength[queueSlot] = 0;
}

static void processKissCommandFrame() {
  if (kissCommandByte == KISS_CMD_RETURN) {
    if (kissInputLength != 0) kissProtocolErrors++;
    else if (usbKissActive) leaveUsbKissMode();
    return;
  }

  const uint8_t port = kissCommandByte >> 4;
  const uint8_t command = kissCommandByte & 0x0F;
  if (port != 0) {
    kissUnsupportedCommands++;
    return;
  }
  if (command == KISS_CMD_DATA) {
    enqueueKissDataFrame(kissInputBuffer, kissInputLength);
    return;
  }
  if (command >= KISS_CMD_TXDELAY && command <= KISS_CMD_FULLDUPLEX) {
    if (kissInputLength != 1) {
      kissProtocolErrors++;
      return;
    }
    const uint8_t value = kissInputBuffer[0];
    switch (command) {
      case KISS_CMD_TXDELAY:
        kissTxDelayUnits = value;
        preambleFlagBytes = kissTimingFlagBytes(value);
        break;
      case KISS_CMD_PERSIST:
        kissPersistence = value;
        break;
      case KISS_CMD_SLOTTIME:
        kissSlotTimeUnits = value;
        break;
      case KISS_CMD_TXTAIL:
        kissTxTailUnits = value;
        trailingFlagBytes = kissTimingFlagBytes(value);
        break;
      case KISS_CMD_FULLDUPLEX:
        kissFullDuplexRequested = value != 0;
        if (kissFullDuplexRequested) kissUnsupportedCommands++;
        break;
      default:
        break;
    }
    kissParameterUpdates++;
    return;
  }
  kissUnsupportedCommands++;
}

static void appendKissInputByte(uint8_t value) {
  if (!kissHaveCommand) {
    kissCommandByte = value;
    kissHaveCommand = true;
    return;
  }
  if (kissInputLength < AX25_MAX_FRAME_NO_FCS_BYTES) {
    kissInputBuffer[kissInputLength++] = value;
  } else {
    kissInputOverflow = true;
  }
}

static void processKissByte(uint8_t value) {
  if (value == KISS_FEND) {
    if (kissInFrame && kissHaveCommand) {
      if (kissEscaped) kissProtocolErrors++;
      if (kissInputOverflow || kissDiscardFrame) kissFramesDropped++;
      else if ((kissCommandByte & 0x0F) == KISS_CMD_DATA &&
               (kissCommandByte >> 4) == 0 && !kissTxQueueCanAccept()) {
        kissPendingFrame = true;
        return;
      } else {
        processKissCommandFrame();
      }
    }
    kissInFrame = usbKissActive;
    kissHaveCommand = false;
    kissInputLength = 0;
    kissCommandByte = 0;
    kissEscaped = false;
    kissInputOverflow = false;
    kissDiscardFrame = false;
    return;
  }
  if (!kissInFrame) return;
  if (value == KISS_FESC) {
    if (kissEscaped) {
      kissProtocolErrors++;
      kissEscaped = false;
    } else {
      kissEscaped = true;
    }
    return;
  }
  if (kissEscaped) {
    kissEscaped = false;
    if (value == KISS_TFEND) appendKissInputByte(KISS_FEND);
    else if (value == KISS_TFESC) appendKissInputByte(KISS_FESC);
    else kissProtocolErrors++;
    return;
  }
  appendKissInputByte(value);
}

static void servicePendingUsbKissFrame() {
  if (!kissPendingFrame || !usbKissActive || !kissTxQueueCanAccept()) return;
  processKissCommandFrame();
  kissPendingFrame = false;
  kissInFrame = usbKissActive;
  kissHaveCommand = false;
  kissInputLength = 0;
  kissCommandByte = 0;
  kissEscaped = false;
  kissInputOverflow = false;
  kissDiscardFrame = false;
}

// =============================================================================
// MODULE 04 — WIFI TCP KISS CLIENT TRANSPORT
// =============================================================================
static bool configureTcpKeepalive(WiFiClient& client) {
  int enabled = 1;
  int idle = KISS_TCP_KEEPALIVE_IDLE_SECONDS;
  int interval = KISS_TCP_KEEPALIVE_INTERVAL_SECONDS;
  int count = KISS_TCP_KEEPALIVE_PROBE_COUNT;
  bool ok = client.setSocketOption(SOL_SOCKET, SO_KEEPALIVE, &enabled, sizeof(enabled)) == 0;
  ok = client.setSocketOption(IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle)) == 0 && ok;
  ok = client.setSocketOption(IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval)) == 0 && ok;
  ok = client.setSocketOption(IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count)) == 0 && ok;
  return ok;
}

static void closeTcpSlot(uint8_t index, const __FlashStringHelper* reason) {
  if (index >= TCP_KISS_CAPACITY || tcpSlots[index].service == TCP_SERVICE_NONE) return;
  TcpKissSlot& slot = tcpSlots[index];
  const uint8_t service = slot.service;
  const uint16_t generation = slot.generation;
  const uint8_t origin = service == TCP_SERVICE_RNS ? ORIGIN_RNS_TCP : ORIGIN_LEGACY_TCP;
  if (slot.pendingFrame) {
    if (service == TCP_SERVICE_RNS) rnsFramesDropped++;
    else kissFramesDropped++;
  }
  slot.client.stop();
  slot.service = TCP_SERVICE_NONE;
  slot.rnsPolicyAtConnect = 0;
  slot.connectedAtMs = 0;
  resetTcpSlotParser(slot);
  purgeKissTxQueueOrigin(origin, index, generation);
  console.print(service == TCP_SERVICE_RNS ? F("RNS-KISS client ") : F("KISS-TCP client "));
  console.print(index);
  console.print(F(" released: "));
  console.println(reason);
}

static void closeAllTcpClients(const __FlashStringHelper* reason) {
  for (uint8_t i = 0; i < TCP_KISS_CAPACITY; i++) closeTcpSlot(i, reason);
}

static void processTcpKissCommandFrame(uint8_t index) {
  TcpKissSlot& slot = tcpSlots[index];
  if (slot.commandByte == KISS_CMD_RETURN) {
    if (slot.inputLength != 0) kissProtocolErrors++;
    else closeTcpSlot(index, F("KISS Return received"));
    return;
  }

  const uint8_t port = slot.commandByte >> 4;
  const uint8_t command = slot.commandByte & 0x0F;
  if (port != 0) {
    kissUnsupportedCommands++;
    return;
  }
  if (command == KISS_CMD_DATA) {
    if (slot.service == TCP_SERVICE_RNS) enqueueRnsDataFrame(slot.inputBuffer, slot.inputLength, index);
    else enqueueKissDataFrame(slot.inputBuffer, slot.inputLength, ORIGIN_LEGACY_TCP, index);
    return;
  }
  if (command >= KISS_CMD_TXDELAY && command <= KISS_CMD_FULLDUPLEX) {
    if (slot.inputLength != 1) {
      kissProtocolErrors++;
      return;
    }
    const uint8_t value = slot.inputBuffer[0];
    switch (command) {
      case KISS_CMD_TXDELAY: slot.txDelayUnits = value; break;
      case KISS_CMD_PERSIST: slot.persistence = value; break;
      case KISS_CMD_SLOTTIME: slot.slotTimeUnits = value; break;
      case KISS_CMD_TXTAIL: slot.txTailUnits = value; break;
      case KISS_CMD_FULLDUPLEX:
        if (value != 0) kissUnsupportedCommands++;  // Radio remains half duplex.
        break;
      default: break;
    }
    kissParameterUpdates++;
    return;
  }
  kissUnsupportedCommands++;
}

static void appendTcpKissInputByte(TcpKissSlot& slot, uint8_t value) {
  if (!slot.haveCommand) {
    slot.commandByte = value;
    slot.haveCommand = true;
    return;
  }
  const size_t capacity = slot.service == TCP_SERVICE_RNS
                              ? RNS_MAX_INFO_LEN : LEGACY_AX25_MAX_FRAME_NO_FCS_BYTES;
  if (slot.inputLength < capacity) slot.inputBuffer[slot.inputLength++] = value;
  else slot.inputOverflow = true;
}

static void processTcpKissByte(uint8_t index, uint8_t value) {
  TcpKissSlot& slot = tcpSlots[index];
  if (value == KISS_FEND) {
    if (slot.inFrame && slot.haveCommand) {
      if (slot.escaped) kissProtocolErrors++;
      if (slot.inputOverflow) {
        if (slot.service == TCP_SERVICE_RNS) rnsFramesDropped++;
        else kissFramesDropped++;
      } else if ((slot.commandByte & 0x0F) == KISS_CMD_DATA &&
                 (slot.commandByte >> 4) == 0 && !kissTxQueueCanAccept()) {
        slot.pendingFrame = true;
        return;
      } else {
        processTcpKissCommandFrame(index);
      }
    }
    // Return may have closed the slot; do not resurrect its parser state.
    if (tcpSlots[index].service == TCP_SERVICE_NONE) return;
    slot.inFrame = true;
    slot.haveCommand = false;
    slot.inputLength = 0;
    slot.commandByte = 0;
    slot.escaped = false;
    slot.inputOverflow = false;
    return;
  }
  if (!slot.inFrame) return;
  if (value == KISS_FESC) {
    if (slot.escaped) {
      kissProtocolErrors++;
      slot.escaped = false;
    } else {
      slot.escaped = true;
    }
    return;
  }
  if (slot.escaped) {
    slot.escaped = false;
    if (value == KISS_TFEND) appendTcpKissInputByte(slot, KISS_FEND);
    else if (value == KISS_TFESC) appendTcpKissInputByte(slot, KISS_FESC);
    else kissProtocolErrors++;
    return;
  }
  appendTcpKissInputByte(slot, value);
}

static void servicePendingTcpKissFrame(uint8_t index) {
  if (index >= TCP_KISS_CAPACITY) return;
  TcpKissSlot& slot = tcpSlots[index];
  if (slot.service == TCP_SERVICE_NONE || !slot.pendingFrame ||
      !kissTxQueueCanAccept()) {
    return;
  }
  const uint8_t service = slot.service;
  const uint16_t generation = slot.generation;
  processTcpKissCommandFrame(index);
  if (tcpSlots[index].service != service || tcpSlots[index].generation != generation) return;
  slot.pendingFrame = false;
  slot.inFrame = true;
  slot.haveCommand = false;
  slot.inputLength = 0;
  slot.commandByte = 0;
  slot.escaped = false;
  slot.inputOverflow = false;
}

static void resetBleKissParser() {
  bleKissInputLength = 0;
  bleKissCommandByte = 0;
  bleKissInFrame = false;
  bleKissHaveCommand = false;
  bleKissEscaped = false;
  bleKissInputOverflow = false;
  bleKissPendingFrame = false;
}

static void appendBleKissInputByte(uint8_t value) {
  if (!bleKissHaveCommand) {
    bleKissCommandByte = value;
    bleKissHaveCommand = true;
  } else if (bleKissInputLength < sizeof(bleKissInputBuffer)) {
    bleKissInputBuffer[bleKissInputLength++] = value;
  } else {
    bleKissInputOverflow = true;
  }
}

static void processBleKissCommandFrame() {
  if (!bleKissHaveCommand) return;
  const uint8_t port = bleKissCommandByte >> 4;
  const uint8_t command = bleKissCommandByte & 0x0F;
  console.print(F("BLE KISS command: port "));
  console.print(port);
  console.print(F(", command 0x"));
  console.println(command, HEX);
  if (command == KISS_CMD_RETURN) {
    if (bleKissInputLength != 0) {
      kissProtocolErrors++;
      console.println(F("BLE KISS Return rejected: payload must be empty"));
    } else {
      console.println(F("BLE KISS Return received; BLE link remains connected"));
    }
    return;
  }
  if (port != 0) {
    kissUnsupportedCommands++;
    console.println(F("BLE KISS command rejected: only port 0 is supported"));
    return;
  }
  if (command == KISS_CMD_DATA) {
    console.print(F("BLE KISS DATA received: "));
    console.print(bleKissInputLength);
    console.println(F(" AX.25 bytes, port 0"));
    if (enqueueKissDataFrame(bleKissInputBuffer, bleKissInputLength, ORIGIN_BLE, 0)) {
      console.print(F("BLE KISS DATA queued; TX queue "));
      console.print(kissTxQueueCount);
      console.print('/');
      console.println(KISS_TX_QUEUE_DEPTH);
    }
    return;
  }
  if (command < KISS_CMD_TXDELAY || command > KISS_CMD_FULLDUPLEX ||
      bleKissInputLength != 1) {
    kissUnsupportedCommands++;
    return;
  }
  const uint8_t value = bleKissInputBuffer[0];
  switch (command) {
    case KISS_CMD_TXDELAY: bleKissTxDelayUnits = value; break;
    case KISS_CMD_PERSIST: bleKissPersistence = value; break;
    case KISS_CMD_SLOTTIME: bleKissSlotTimeUnits = value; break;
    case KISS_CMD_TXTAIL: bleKissTxTailUnits = value; break;
    case KISS_CMD_FULLDUPLEX:
    if (value != 0) {
      kissUnsupportedCommands++;
      console.println(F("BLE KISS full-duplex request refused; radio is half duplex"));
    }
      break;
    default: break;
  }
  kissParameterUpdates++;
}

static void processBleKissByte(uint8_t value) {
  if (value == KISS_FEND) {
    if (bleKissInFrame && bleKissHaveCommand) {
      if (bleKissEscaped) kissProtocolErrors++;
      if (bleKissInputOverflow) {
        kissFramesDropped++;
        console.println(F("BLE KISS input frame rejected: AX.25 frame exceeds parser capacity"));
      } else if ((bleKissCommandByte & 0x0F) == KISS_CMD_DATA &&
                 (bleKissCommandByte >> 4) == 0 && !kissTxQueueCanAccept()) {
        bleKissPendingFrame = true;
        return;
      } else {
        processBleKissCommandFrame();
      }
    }
    bleKissInFrame = true;
    bleKissHaveCommand = false;
    bleKissInputLength = 0;
    bleKissCommandByte = 0;
    bleKissEscaped = false;
    bleKissInputOverflow = false;
    return;
  }
  if (!bleKissInFrame) return;
  if (value == KISS_FESC) {
    if (bleKissEscaped) {
      kissProtocolErrors++;
      bleKissEscaped = false;
      console.println(F("BLE KISS protocol error: repeated FESC"));
    } else {
      bleKissEscaped = true;
    }
    return;
  }
  if (bleKissEscaped) {
    bleKissEscaped = false;
    if (value == KISS_TFEND) appendBleKissInputByte(KISS_FEND);
    else if (value == KISS_TFESC) appendBleKissInputByte(KISS_FESC);
    else {
      kissProtocolErrors++;
      console.print(F("BLE KISS protocol error: invalid escape 0x"));
      console.println(value, HEX);
    }
    return;
  }
  appendBleKissInputByte(value);
}

static void serviceBleKissInput() {
  static uint32_t reportedWriteEvents = 0;
  static uint32_t reportedBytesReceived = 0;
  uint32_t writeEvents;
  uint32_t bytesReceived;
  portENTER_CRITICAL(&bleKissRxMux);
  writeEvents = bleKissRxWriteEvents;
  bytesReceived = bleKissRxBytesReceived;
  portEXIT_CRITICAL(&bleKissRxMux);
  if (writeEvents != reportedWriteEvents) {
    console.print(F("BLE ATT writes received: "));
    console.print(writeEvents - reportedWriteEvents);
    console.print(F(" event(s), "));
    console.print(bytesReceived - reportedBytesReceived);
    console.println(F(" byte(s) total"));
    reportedWriteEvents = writeEvents;
    reportedBytesReceived = bytesReceived;
  }

  if (bleKissConnectPending) {
    bleKissConnectPending = false;
    console.println(F("BLE KISS client connected; waiting for KISS port-0 data"));
  }
  if (bleKissDisconnectPending) {
    bleKissDisconnectPending = false;
    console.println(F("BLE KISS client disconnected"));
    if (bleKissPendingFrame) kissFramesDropped++;
    purgeKissTxQueueOrigin(ORIGIN_BLE, 0, bleKissGeneration);
    resetBleKissParser();
    portENTER_CRITICAL(&bleKissRxMux);
    bleKissRxTail = bleKissRxHead;
    bleKissRxOverflow = false;
    portEXIT_CRITICAL(&bleKissRxMux);
    bleKissTxHead = bleKissTxTail = 0;
  }
  if (!bleKissConnected) return;

  bool overflowed = false;
  portENTER_CRITICAL(&bleKissRxMux);
  if (bleKissRxOverflow) {
    bleKissRxTail = bleKissRxHead;
    bleKissRxOverflow = false;
    overflowed = true;
  }
  portEXIT_CRITICAL(&bleKissRxMux);
  if (overflowed) {
    bleKissRxDropped++;
    if (bleKissPendingFrame) kissFramesDropped++;
    resetBleKissParser();
    console.println(F("BLE KISS input ring overflow; partial KISS frame discarded"));
  }

  if (bleKissPendingFrame && kissTxQueueCanAccept()) {
    processBleKissCommandFrame();
    bleKissPendingFrame = false;
    bleKissInFrame = true;
    bleKissHaveCommand = false;
    bleKissInputLength = 0;
    bleKissCommandByte = 0;
    bleKissEscaped = false;
    bleKissInputOverflow = false;
  }
  for (uint16_t budget = 0; budget < 512 && !bleKissPendingFrame; budget++) {
    uint8_t value = 0;
    bool available = false;
    portENTER_CRITICAL(&bleKissRxMux);
    if (bleKissRxTail != bleKissRxHead) {
      value = bleKissRxRing[bleKissRxTail];
      bleKissRxTail = (bleKissRxTail + 1) & BLE_KISS_RX_RING_MASK;
      available = true;
    }
    portEXIT_CRITICAL(&bleKissRxMux);
    if (!available) break;
    processBleKissByte(value);
  }
}

static void initializeBleKiss() {
  char bleDeviceName[12];
  snprintf(bleDeviceName, sizeof(bleDeviceName), "SAR-%u",
           static_cast<unsigned>(wifiSubnet));
  BLEDevice::init(bleDeviceName);
  BLEDevice::setMTU(247);
  BLEServer* server = BLEDevice::createServer();
  if (server == nullptr) {
    console.println(F("BLE KISS initialization failed: GATT server unavailable"));
    return;
  }
  server->setCallbacks(new TowerBleServerCallbacks());
  BLEService* service = server->createService(KISS_BLE_SERVICE_UUID);
  if (service == nullptr) {
    console.println(F("BLE KISS initialization failed: GATT service unavailable"));
    return;
  }
  bleKissNotifyCharacteristic = service->createCharacteristic(
      KISS_BLE_NOTIFY_UUID,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  if (bleKissNotifyCharacteristic == nullptr) {
    console.println(F("BLE KISS initialization failed: notify characteristic unavailable"));
    return;
  }
#if defined(CONFIG_BLUEDROID_ENABLED)
  bleKissNotifyCharacteristic->addDescriptor(new BLE2902());
#endif
  BLECharacteristic* writeCharacteristic = service->createCharacteristic(
      KISS_BLE_WRITE_UUID,
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  if (writeCharacteristic == nullptr) {
    console.println(F("BLE KISS initialization failed: write characteristic unavailable"));
    return;
  }
  writeCharacteristic->setCallbacks(new TowerBleWriteCallbacks());
  service->start();
  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(KISS_BLE_SERVICE_UUID);
  advertising->setScanResponse(true);
  BLEDevice::startAdvertising();
  bleKissReady = true;
  console.print(F("BLE KISS ready: "));
  console.print(bleDeviceName);
  console.println(F(", standard KISS port 0"));
}

// =============================================================================
// MODULE 07 — TARGETED STRESS STATUS, SENDER AND RECEIVER ACCOUNTING
// =============================================================================
static void printStressStatus(bool result) {
  if (stressRunId == 0) {
    console.println(F("Stress: no sender run since boot"));
  } else {
    console.print(F("Stress sender run=0x"));
    console.print(stressRunId, HEX);
    console.print(F(" state="));
    console.println(stressActive ? (stressStopRequested ? F("stopping") : F("active"))
                                 : (result ? F("stopped/completed") : F("idle")));
    console.print(F("Stress target: "));
    console.println(stressTarget);
    console.print(F("Stress info bytes / requested frames: "));
    console.print(stressPayloadLength);
    console.print(F(" / "));
    if (stressUnlimited) console.println(F("UNLIMIT"));
    else console.println(stressRequestedFrames);
    console.print(F("Stress sender started / completed / start failures / in flight: "));
    console.print(stressStartedFrames); console.print('/');
    console.print(stressCompletedFrames); console.print('/');
    console.print(stressStartFailures); console.print('/');
    console.println(stressTxInFlight ? 1 : 0);
    console.print(F("Stress sender completed information bytes: "));
    console.println(static_cast<unsigned long long>(stressCompletedPayloadBytes));
    console.println(F("Sender completion is local radio TX only, NOT receiver delivery"));
    if (stressStartedAtMs) {
      const uint32_t endMs = stressCompletedAtMs ? stressCompletedAtMs : millis();
      console.print(F("Stress sender elapsed milliseconds: "));
      console.println(endMs - stressStartedAtMs);
    }
  }

  if (!stressRxHaveRun) {
    console.println(F("Stress receiver: no STR1 run received"));
    return;
  }
  console.print(F("Stress receiver run=0x")); console.print(stressRxRunId, HEX);
  console.print(F(" source=")); console.println(stressRxSource);
  console.print(F("Stress RX frames / inferred gaps / duplicates / out of order: "));
  console.print(stressRxReceived); console.print('/');
  console.print(stressRxGaps); console.print('/');
  console.print(stressRxDuplicates); console.print('/');
  console.println(stressRxOutOfOrder);
  console.print(F("Stress RX payload errors / information bytes: "));
  console.print(stressRxPayloadErrors); console.print('/');
  console.println(static_cast<unsigned long long>(stressRxPayloadBytes));
  console.print(F("Stress RX last RSSI / elapsed ms / idle ms: "));
  console.print(stressRxLastRssi, 1); console.print('/');
  console.print(stressRxLastAtMs - stressRxStartedAtMs); console.print('/');
  console.println(millis() - stressRxLastAtMs);
}

static void stopStress(const __FlashStringHelper* reason, bool finishCurrent) {
  if (!stressActive) return;
  if (finishCurrent && stressTxInFlight) {
    stressStopRequested = true;
    console.print(F("Stress will stop after the current frame: "));
    console.println(reason);
    return;
  }
  stressActive = false;
  stressStopRequested = false;
  stressNextTxAtMs = 0;
  console.print(F("Stress sender stopped: "));
  console.println(reason);
}

static bool startStress(const char* destination, uint16_t payloadLength,
                        uint32_t count, bool unlimited) {
  char target[AX25_CALLSIGN_LEN + 1];
  if (!normalizeCallsign(destination, target) || strcmp(target, "CQ") == 0) {
    console.println(F("Stress requires a specific target callsign; CQ/broadcast is not accepted"));
    return false;
  }
  if (stressActive) {
    console.println(F("Stress already active; use /stress STATUS or /stress STOP"));
    return false;
  }
  if (kissAnyActive() || kissTxQueueCount != 0 || diagnosticPingPending ||
      autoPongCount != 0 || txBusy || linkState != LINK_RX || !receiverRunning) {
    console.println(F("Stress requires an idle diagnostic link and no KISS clients/queued traffic"));
    return false;
  }
  if (payloadLength < STRESS_HEADER_BYTES || payloadLength > LEGACY_AX25_MAX_INFO_LEN ||
      (!unlimited && count == 0)) {
    console.println(F("Stress parameters refused: info=16..256 bytes, count>0 or UNLIMIT"));
    return false;
  }

  clearDiagnosticRadioState();
  copyText(stressTarget, sizeof(stressTarget), target);
  stressActive = true;
  stressUnlimited = unlimited;
  stressStopRequested = false;
  stressTxInFlight = false;
  stressRunId = static_cast<uint16_t>(esp_random());
  if (stressRunId == 0) stressRunId = 1;
  stressNextSequence = 1;
  stressRequestedFrames = unlimited ? 0 : count;
  stressStartedFrames = 0;
  stressCompletedFrames = 0;
  stressStartFailures = 0;
  stressStartedAtMs = millis();
  stressCompletedAtMs = 0;
  stressNextTxAtMs = stressStartedAtMs;
  stressCompletedPayloadBytes = 0;
  stressPayloadLength = payloadLength;
  console.print(F("Stress run 0x")); console.print(stressRunId, HEX);
  console.print(F(" started: target=")); console.print(stressTarget);
  console.print(F(", info=")); console.print(stressPayloadLength);
  console.print(F(" bytes, frames="));
  if (unlimited) console.println(F("UNLIMIT"));
  else console.println(stressRequestedFrames);
  console.println(F("Use /stress STOP; unlimited runs are never saved in NVS"));
  console.println(F("Read /stress STATUS or RESULT on the target for received-link counters"));
  return true;
}

static void startNextStressFrame() {
  uint8_t info[LEGACY_AX25_MAX_INFO_LEN];
  memcpy(info, "STR1", 4);
  info[4] = stressRunId & 0xFF;
  info[5] = (stressRunId >> 8) & 0xFF;
  info[6] = 0;
  info[7] = STRESS_HEADER_BYTES;
  const uint32_t sequence = stressNextSequence;
  info[8] = sequence & 0xFF;
  info[9] = (sequence >> 8) & 0xFF;
  info[10] = (sequence >> 16) & 0xFF;
  info[11] = (sequence >> 24) & 0xFF;
  info[12] = stressPayloadLength & 0xFF;
  info[13] = (stressPayloadLength >> 8) & 0xFF;
  info[14] = 0xA5;
  info[15] = 0x5A;
  for (size_t i = STRESS_HEADER_BYTES; i < stressPayloadLength; i++) {
    info[i] = stressExpectedPayloadByte(stressRunId, sequence, i - STRESS_HEADER_BYTES);
  }

  preambleFlagBytes = PREAMBLE_FLAG_BYTES;
  trailingFlagBytes = TRAILING_FLAG_BYTES;
  if (!buildG3ruhBitstream(sourceCallsign, stressTarget, info, stressPayloadLength)) {
    stressStartFailures++;
    stopStress(F("failed to build stress frame"), false);
    return;
  }
  txFramesQueued++;
  if (!transmitPreparedFrame()) {
    stressStartFailures++;
    stopStress(F("radio failed to start stress frame"), false);
    return;
  }
  stressTxInFlight = true;
  stressStartedFrames++;
  stressNextSequence++;
  if (stressNextSequence == 0) stressNextSequence = 1;
}

static void serviceStress() {
  if (!stressActive || stressTxInFlight) return;
  if (stressStopRequested) {
    stopStress(F("operator STOP"), false);
    return;
  }
  if (!stressUnlimited && stressStartedFrames >= stressRequestedFrames) {
    stopStress(F("requested frame count completed"), false);
    return;
  }
  if (txBusy || linkState != LINK_RX || !receiverRunning || kissAnyActive() ||
      static_cast<int32_t>(millis() - stressNextTxAtMs) < 0) {
    return;
  }
  if (!channelAccessReady(KISS_DEFAULT_PERSISTENCE,
                          KISS_DEFAULT_SLOTTIME_UNITS)) return;
  startNextStressFrame();
}

// =============================================================================
// MODULE 04 — WIFI / HTTPS MANAGEMENT AND TOWER NETWORK SERVICE
// =============================================================================
static void dropKissForModeTransition() {
  clearDiagnosticRadioState();
  stopStress(F("regulatory mode transition"), false);
  closeAllTcpClients(F("regulatory mode transition"));
  if (usbKissActive) leaveUsbKissMode();
  resetKissParser();
  clearKissTxQueue();
}

// MODULE 01 — SESSION-SCOPED RNS TRANSFORM POLICY
// Permission changes never reinterpret or transform an existing raw RNS packet.
// They invalidate RNS transport sessions and queued RNS traffic instead.
static uint8_t closeRnsTcpClients(const __FlashStringHelper* reason) {
  uint8_t closed = 0;
  for (uint8_t i = 0; i < TCP_KISS_CAPACITY; i++) {
    if (tcpSlots[i].service != TCP_SERVICE_RNS) continue;
    closeTcpSlot(i, reason);
    closed++;
  }
  return closed;
}

static void printRnsTransformPolicy() {
  console.print(F("RNS transform permissions: compression="));
  console.print(compressionAllowed ? F("ALLOWED") : F("PROHIBITED"));
  console.print(F(", encryption="));
  console.println(encryptionAllowed ? F("ALLOWED") : F("PROHIBITED"));
  console.println(F("Permission only: V7 does not transform or classify raw RNS payloads"));
}

static bool changeRnsTransformPolicy(bool newCompressionAllowed,
                                     bool newEncryptionAllowed,
                                     const char* source) {
  if (txBusy || linkState == LINK_TX) {
    snprintf(lastPolicyAlert, sizeof(lastPolicyAlert),
             "%s POLICY ALERT: change refused during radio TX; previous policy remains active",
             source);
    console.println(lastPolicyAlert);
    return false;
  }
  if (compressionAllowed == newCompressionAllowed &&
      encryptionAllowed == newEncryptionAllowed) {
    console.println(F("RNS transform policy unchanged; no sessions were severed"));
    return true;
  }

  compressionAllowed = newCompressionAllowed;
  encryptionAllowed = newEncryptionAllowed;
  rnsPolicyGeneration++;
  if (rnsPolicyGeneration == 0) rnsPolicyGeneration = 1;
  rnsPolicyChanges++;

  // Purge first so closeTcpSlot() cannot leave any same-origin entry behind.
  const uint32_t dropsBefore = rnsFramesDropped;
  purgeKissTxQueueOrigin(ORIGIN_RNS_TCP, 0, 0, true);
  const uint8_t closed = closeRnsTcpClients(F("RNS transform policy changed"));
  rnsPolicyFramesDropped += rnsFramesDropped - dropsBefore;
  rnsPolicySessionsClosed += closed;

  snprintf(lastPolicyAlert, sizeof(lastPolicyAlert),
           "%s POLICY ALERT: generation=%lu compression=%s encryption=%s; "
           "RNS clients closed=%u queued RNS frames dropped=%lu; legacy KISS retained",
           source, static_cast<unsigned long>(rnsPolicyGeneration),
           compressionAllowed ? "ALLOWED" : "PROHIBITED",
           encryptionAllowed ? "ALLOWED" : "PROHIBITED",
           static_cast<unsigned>(closed),
           static_cast<unsigned long>(rnsFramesDropped - dropsBefore));
  console.println(lastPolicyAlert);
  console.println(F("POLICY ALERT: RNS applications must reconnect and re-establish Links"));
  console.println(F("POLICY ALERT: existing packet payloads were not decrypted or decompressed"));
  return true;
}

static bool activateRegulatoryProfile(uint8_t newMode, const char* callsign,
                                      bool hamCompressionAllowed,
                                      bool hamEncryptionAllowed,
                                      const char* source) {
  char candidate[AX25_CALLSIGN_LEN + 1];
  if (newMode == REG_MODE_HAM &&
      (callsign == nullptr || !normalizeCallsign(callsign, candidate))) {
    console.println(F("Mode change refused: ham operation requires a valid callsign"));
    return false;
  }
  if (newMode != REG_MODE_ISM && newMode != REG_MODE_HAM) return false;
  if (txBusy || linkState == LINK_TX) {
    snprintf(lastPolicyAlert, sizeof(lastPolicyAlert),
             "%s POLICY ALERT: mode change refused during radio TX; previous profile remains active",
             source);
    console.println(lastPolicyAlert);
    return false;
  }

  const uint8_t rnsClosed = activeTcpClients(TCP_SERVICE_RNS);
  dropKissForModeTransition();
  if (newMode == REG_MODE_HAM) {
    copyText(licensedCallsign, sizeof(licensedCallsign), candidate);
    regulatoryMode = REG_MODE_HAM;
    compressionAllowed = hamCompressionAllowed;
    encryptionAllowed = hamEncryptionAllowed;
    // Entering HAM keeps the saved HAM frequency when it is legal; otherwise
    // start at the fixed 434.500 MHz channel until /freq selects another.
    if (!frequencyAllowed(REG_MODE_HAM, hamFrequencyHz)) {
      hamFrequencyHz = DEFAULT_FREQUENCY_HZ;
    }
    activeFrequencyHz = hamFrequencyHz;
  } else {
    licensedCallsign[0] = '\0';
    regulatoryMode = REG_MODE_ISM;
    activeFrequencyHz = ISM_FIXED_FREQUENCY_HZ;
    compressionAllowed = true;
    encryptionAllowed = true;
  }
  copySourceIdentityForMode();
  rnsPolicyGeneration++;
  if (rnsPolicyGeneration == 0) rnsPolicyGeneration = 1;
  rnsPolicyChanges++;
  rnsPolicySessionsClosed += rnsClosed;
  reportSaveResult();

  snprintf(lastPolicyAlert, sizeof(lastPolicyAlert),
           "%s POLICY ALERT: %s active; compression=%s encryption=%s; "
           "all KISS/RNS sessions invalidated",
           source, regulatoryMode == REG_MODE_HAM ? "HAM" : "ISM",
           compressionAllowed ? "ALLOWED" : "PROHIBITED",
           encryptionAllowed ? "ALLOWED" : "PROHIBITED");
  console.println(lastPolicyAlert);
  printRnsTransformPolicy();
  console.println(F("Power remains hard-locked to -2 dBm"));
  if (!startReceiver()) console.println(F("Radio restart failed; TX remains inhibited"));
  return true;
}

// Shared by the USB console and HTTPS. Tokens are order-independent after CALL,
// duplicates and unknown options are rejected, and omissions always mean OFF.
static bool parseHamActivationArguments(String arguments, char* candidate,
                                        bool* allowCompression, bool* allowEncryption) {
  if (candidate == nullptr || allowCompression == nullptr || allowEncryption == nullptr) {
    return false;
  }
  *allowCompression = false;
  *allowEncryption = false;
  bool haveCallsign = false;
  bool compressionSeen = false;
  bool encryptionSeen = false;
  arguments.trim();

  while (arguments.length() > 0) {
    arguments.trim();
    if (arguments.length() == 0) break;
    const int separator = arguments.indexOf(' ');
    const String token = separator < 0 ? arguments : arguments.substring(0, separator);
    arguments = separator < 0 ? "" : arguments.substring(separator + 1);

    if (!haveCallsign) {
      if (!normalizeCallsign(token.c_str(), candidate)) return false;
      haveCallsign = true;
    } else if (token.equalsIgnoreCase("COMPRESSION") && !compressionSeen) {
      compressionSeen = true;
      *allowCompression = true;
    } else if (token.equalsIgnoreCase("ENCRYPTION") && !encryptionSeen) {
      encryptionSeen = true;
      *allowEncryption = true;
    } else {
      return false;
    }
  }
  return haveCallsign;
}

static String managementJson() {
  String json = F("{\"src\":\"");
  json += sourceCallsign;
  json += F("\",\"mode\":\""); json += (regulatoryMode == REG_MODE_HAM ? "HAM" : "ISM");
  json += F("\",\"persisted_mode\":\"");
  json += (regulatoryMode == REG_MODE_HAM ? "HAM" : "ISM");
  json += F("\",\"ham_callsign\":\""); json += licensedCallsign;
  json += F("\",\"ism_frequency_fixed\":true");
  json += F(",\"ism_frequency_hz\":"); json += ISM_FIXED_FREQUENCY_HZ;
  json += F(",\"ham_frequency_hz\":"); json += hamFrequencyHz;
  json += F(",\"subnet\":"); json += wifiSubnet;
  json += F(",\"ip\":\""); json += WiFi.softAPIP().toString();
  json += F("\",\"legacy_tcp_clients\":"); json += activeTcpClients(TCP_SERVICE_LEGACY);
  json += F(",\"rns_tcp_clients\":"); json += activeTcpClients(TCP_SERVICE_RNS);
  json += F(",\"compression_allowed\":"); json += compressionAllowed ? "true" : "false";
  json += F(",\"encryption_allowed\":"); json += encryptionAllowed ? "true" : "false";
  json += F(",\"rns_policy_generation\":"); json += rnsPolicyGeneration;
  json += F(",\"rns_policy_changes\":"); json += rnsPolicyChanges;
  json += F(",\"rns_policy_sessions_closed\":"); json += rnsPolicySessionsClosed;
  json += F(",\"rns_policy_frames_dropped\":"); json += rnsPolicyFramesDropped;
  json += F(",\"rns_transforms_implemented\":false");
  json += F(",\"full_rns_transport_implemented\":false");
  json += F(",\"tcp_capacity\":"); json += TCP_KISS_CAPACITY;
  json += F(",\"kiss_usb\":"); json += usbKissActive ? "true" : "false";
  json += F(",\"legacy_kiss_port\":"); json += KISS_TCP_PORT;
  json += F(",\"rns_kiss_port\":"); json += RNS_TCP_PORT;
  json += F(",\"application_idle_timeout\":0");
  json += F(",\"keepalive_idle\":"); json += KISS_TCP_KEEPALIVE_IDLE_SECONDS;
  json += F(",\"keepalive_interval\":"); json += KISS_TCP_KEEPALIVE_INTERVAL_SECONDS;
  json += F(",\"keepalive_count\":"); json += KISS_TCP_KEEPALIVE_PROBE_COUNT;
  json += F(",\"queue\":"); json += kissTxQueueCount;
  json += F(",\"queue_capacity\":"); json += KISS_TX_QUEUE_DEPTH;
  json += F(",\"csma_enabled\":true");
  json += F(",\"cca_rssi_threshold_dbm\":"); json += csmaRssiThresholdDbm;
  json += F(",\"cca_hang_ms\":"); json += csmaHangTimeMs;
  json += F(",\"cca_runtime_override\":"); json += csmaRuntimeOverride ? "true" : "false";
  json += F(",\"current_rssi_dbm\":"); json += carrierSenseRssiDbm;
  json += F(",\"carrier_busy\":"); json += carrierBusy ? "true" : "false";
  json += F(",\"csma_waiting\":"); json += csmaSlotScheduled ? "true" : "false";
  json += F(",\"ble_kiss_connected\":"); json += bleKissConnected ? "true" : "false";
  json += F(",\"ble_kiss_rx_dropped\":"); json += bleKissRxDropped;
  json += F(",\"ble_kiss_tx_dropped\":"); json += bleKissTxDropped;
  json += F(",\"free_heap_bytes\":"); json += ESP.getFreeHeap();
  json += F(",\"identity_rejections\":"); json += kissIdentityRejections;
  json += F(",\"stress_active\":"); json += stressActive ? "true" : "false";
  json += F("}");
  return json;
}

static bool managementAuthorized(httpd_req_t* request) {
  const size_t headerSize = httpd_req_get_hdr_value_len(request, "Authorization") + 1;
  if (headerSize < 8 || headerSize > 160) return false;
  char authorization[160];
  if (httpd_req_get_hdr_value_str(request, "Authorization", authorization,
                                  sizeof(authorization)) != ESP_OK ||
      strncmp(authorization, "Basic ", 6) != 0) {
    return false;
  }
  uint8_t decoded[96];
  size_t decodedLength = 0;
  const int result = mbedtls_base64_decode(
      decoded, sizeof(decoded) - 1, &decodedLength,
      reinterpret_cast<const uint8_t*>(authorization + 6), strlen(authorization + 6));
  char expected[80];
  snprintf(expected, sizeof(expected), "admin:%s", ADMIN_PASSWORD);
  const bool valid = result == 0 && decodedLength == strlen(expected) &&
                     memcmp(decoded, expected, decodedLength) == 0;
  memset(decoded, 0, sizeof(decoded));
  memset(authorization, 0, sizeof(authorization));
  return valid;
}

static bool requireManagementAuth(httpd_req_t* request) {
  if (managementAuthorized(request)) return true;
  httpd_resp_set_status(request, "401 Unauthorized");
  httpd_resp_set_hdr(request, "WWW-Authenticate", "Basic realm=\"tower\"");
  httpd_resp_set_type(request, "text/plain; charset=utf-8");
  httpd_resp_sendstr(request, "Administrator authentication required (user: admin).\n");
  return false;
}

static esp_err_t managementStatusJsonHandler(httpd_req_t* request) {
  if (!requireManagementAuth(request)) return ESP_OK;
  const String json = managementJson();
  httpd_resp_set_type(request, "application/json");
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  return httpd_resp_send(request, json.c_str(), json.length());
}

static esp_err_t managementPageHandler(httpd_req_t* request) {
  if (!requireManagementAuth(request)) return ESP_OK;
  String page = F("<!doctype html><html><head><meta charset=utf-8>"
                  "<meta name=viewport content='width=device-width,initial-scale=1'>"
                  "<title>Tower management</title><style>body{font-family:sans-serif;"
                  "max-width:760px;margin:2em auto;padding:0 1em;background:#101820;color:#eee}"
                  "input,button{font-size:1em;padding:.5em;margin:.3em}section{border:1px solid #567;"
                  "padding:1em;margin:1em 0}code{color:#9ef}</style></head><body>"
                  "<h1>WiFi-tower-"); page += wifiSubnet;
  page += F("</h1><p>Node <code>"); page += sourceCallsign;
  page += F("</code> &middot; mode <code>"); page += regulatoryModeName();
  page += F("</code><br>IP <code>"); page += WiFi.softAPIP().toString();
  page += F("</code><br>Frequency "); page += String(activeFrequencyHz / 1000000.0f, 3);
  page += F(" MHz<br>Legacy AX.25 KISS port 8001 clients: ");
  page += activeTcpClients(TCP_SERVICE_LEGACY);
  page += F("<br>Reticulum raw-RNS KISS port 8002 clients: ");
  page += activeTcpClients(TCP_SERVICE_RNS);
  page += F("<br>Total KISS-TCP capacity: "); page += TCP_KISS_CAPACITY;
  page += F("<br>USB KISS: "); page += usbKissActive ? "active" : "inactive";
  page += F("<br>BLE KISS: "); page += bleKissConnected ? "connected" : "disconnected";
  page += F("<br>Carrier sense: "); page += csmaRssiThresholdDbm; page += F(" dBm / ");
  page += csmaHangTimeMs; page += F(" ms hang");
  page += F("<br>Free heap: "); page += ESP.getFreeHeap(); page += F(" bytes");
  page += F("<br>Stress sender: "); page += stressActive ? "active" : "inactive";
  page += F("<br>Idle policy: no KISS inactivity timeout; TCP keepalive 60 s + 3 x 10 s probes");
  page += F("<br>Queued KISS frames: "); page += kissTxQueueCount;
  page += F("<br>Identity rejections: "); page += kissIdentityRejections;
  page += F("<br>RNS policy generation / changes: "); page += rnsPolicyGeneration;
  page += F(" / "); page += rnsPolicyChanges;
  page += F("</p><section><h2>Latest policy alert</h2><p><code>");
  page += lastPolicyAlert;
  page += F("</code></p></section>"
            "<section><h2>RNS transform permissions</h2><p>Compression: <strong>");
  page += compressionAllowed ? "ALLOWED" : "PROHIBITED";
  page += F("</strong> &middot; Encryption: <strong>");
  page += encryptionAllowed ? "ALLOWED" : "PROHIBITED";
  page += F("</strong></p><p><strong>Permission only:</strong> V7 does not compress, "
            "encrypt, decrypt, decompress, classify or rewrite raw RNS payloads. "
            "End-to-end application encryption may still be present and requires "
            "separate regulatory review.</p>"
            "<p>Every actual change closes all RNS-KISS clients and drops their queued "
            "frames so applications must reconnect and re-establish Reticulum Links. "
            "Legacy AX.25 KISS clients remain connected. Changes are session-only.</p>"
            "<form method=post action=/policy><input type=hidden name=compression value='");
  page += compressionAllowed ? "off" : "on";
  page += F("'><input type=hidden name=encryption value='");
  page += encryptionAllowed ? "on" : "off";
  page += F("'><button>");
  page += compressionAllowed ? "Prohibit compression" : "Allow compression";
  page += F("</button></form><form method=post action=/policy>"
            "<input type=hidden name=compression value='");
  page += compressionAllowed ? "on" : "off";
  page += F("'><input type=hidden name=encryption value='");
  page += encryptionAllowed ? "off" : "on";
  page += F("'><button>");
  page += encryptionAllowed ? "Prohibit encryption" : "Allow encryption";
  page += F("</button></form></section>"
            "<section><h2>KISS connections</h2><form method=post action=/release>"
            "<button>Disconnect all KISS-TCP clients</button></form></section>"
            "<section><h2>Regulatory mode</h2>"
            "<p>ISM frequency is fixed at 434.500 MHz. A declared ham licence, mode "
            "and HAM frequency persist across reboots. /ism or the button below clears "
            "the saved licence and returns to unlicensed ISM-only operation.</p>"
            "<form method=post action=/mode><input type=hidden name=mode value=ism>"
            "<button>Clear saved licence and return to ISM</button></form>"
            "<form method=post action=/mode><input type=hidden name=mode value=ham>"
            "<input name=call maxlength=6 required pattern='[A-Za-z0-9]{1,6}' placeholder=CALLSIGN value='");
  page += licensedCallsign;
  page += F("'>"
            "<label><input type=checkbox name=compression value=on> COMPRESSION</label>"
            "<label><input type=checkbox name=encryption value=on> ENCRYPTION</label>"
            "<button>Save/activate licensed ham profile</button></form>"
            "<form method=post action=/freq><input name=frequency placeholder='431.000 or 431000000' "
            "pattern='[0-9.]+' required><button>Set HAM frequency</button></form>"
            "<p>Callsign alone leaves both permissions prohibited for this boot. Enable either option "
            "only when the operator has confirmed that the local region permits it. "
            "Mode changes drop all queued KISS traffic and clients. HAM frequency must be in "
            "430.000-440.000 MHz; the operator remains responsible for band-plan use.</p></section>"
            "<section><h2>WiFi subnet</h2><form method=post action=/subnet>"
            "<input name=subnet type=number min=0 max=255 required value='"); page += wifiSubnet;
  page += F("'><button>Save subnet and reboot</button></form>"
            "<p>Changes 192.168.x.0/24 and the SSID. The AX.25 node ID does not change.</p></section>"
            "<p><a href=/status.json style='color:#9ef'>JSON status</a></p></body></html>");
  httpd_resp_set_type(request, "text/html; charset=utf-8");
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  return httpd_resp_send(request, page.c_str(), page.length());
}

static String formValue(const String& body, const char* key) {
  String prefix = String(key) + "=";
  int start = body.indexOf(prefix);
  if (start < 0 || (start > 0 && body[start - 1] != '&')) return "";
  start += prefix.length();
  int end = body.indexOf('&', start);
  if (end < 0) end = body.length();
  return body.substring(start, end);
}

static bool scheduleManagementAction(uint8_t action, const String& argument) {
  if (managementAction != MGMT_NONE) return false;
  argument.toCharArray(managementArgument, sizeof(managementArgument));
  managementAction = action;
  return true;
}

static esp_err_t managementPostHandler(httpd_req_t* request) {
  if (!requireManagementAuth(request)) return ESP_OK;
  const bool isRelease = strcmp(request->uri, "/release") == 0;
  if ((request->content_len == 0 && !isRelease) || request->content_len > 127) {
    return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid form size");
  }
  char bodyBuffer[128];
  size_t received = 0;
  while (received < request->content_len) {
    const int count = httpd_req_recv(request, bodyBuffer + received,
                                    request->content_len - received);
    if (count <= 0) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Read failed");
    received += count;
  }
  bodyBuffer[received] = '\0';
  const String body(bodyBuffer);
  bool accepted = false;
  if (strcmp(request->uri, "/mode") == 0) {
    const String mode = formValue(body, "mode");
    if (mode == "ism") {
      accepted = scheduleManagementAction(MGMT_ISM, "");
    } else if (mode == "ham") {
      const String compression = formValue(body, "compression");
      const String encryption = formValue(body, "encryption");
      if ((compression.length() == 0 || compression == "on") &&
          (encryption.length() == 0 || encryption == "on")) {
        String arguments = formValue(body, "call");
        if (compression == "on") arguments += " COMPRESSION";
        if (encryption == "on") arguments += " ENCRYPTION";
        accepted = scheduleManagementAction(MGMT_HAM, arguments);
      }
    }
  } else if (strcmp(request->uri, "/freq") == 0) {
    accepted = scheduleManagementAction(MGMT_HAM_FREQ, formValue(body, "frequency"));
  } else if (strcmp(request->uri, "/policy") == 0) {
    const String compression = formValue(body, "compression");
    const String encryption = formValue(body, "encryption");
    if ((compression == "on" || compression == "off") &&
        (encryption == "on" || encryption == "off")) {
      const String arguments = (compression == "on" ? "1," : "0,") +
                               String(encryption == "on" ? "1" : "0");
      accepted = scheduleManagementAction(MGMT_POLICY, arguments);
    }
  } else if (strcmp(request->uri, "/subnet") == 0) {
    accepted = scheduleManagementAction(MGMT_SUBNET, formValue(body, "subnet"));
  } else if (strcmp(request->uri, "/release") == 0) {
    accepted = scheduleManagementAction(MGMT_RELEASE_KISS, "");
  }
  if (!accepted) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid/busy action");
  httpd_resp_set_type(request, "text/plain; charset=utf-8");
  return httpd_resp_sendstr(request, "Accepted. Refresh status; subnet changes reboot the node.\n");
}

static bool startHttpsManagement() {
  const size_t passwordLength = strlen(ADMIN_PASSWORD);
  if (passwordLength < 8 || passwordLength > 63 ||
      strcmp(ADMIN_PASSWORD, "CHANGE_THIS_PASSWORD") == 0) {
    console.println(F("HTTPS disabled: set a unique ADMIN_PASSWORD in the second source line"));
    return false;
  }
  httpd_ssl_config_t config = HTTPD_SSL_CONFIG_DEFAULT();
  config.servercert = towerServerCert;
  config.servercert_len = towerServerCertLen;
  config.prvtkey_pem = towerServerKey;
  config.prvtkey_len = towerServerKeyLen;
  config.httpd.max_uri_handlers = 7;
  config.httpd.stack_size = 10240;
  config.httpd.task_priority = 1;
  config.httpd.lru_purge_enable = true;
  if (httpd_ssl_start(&managementHttps, &config) != ESP_OK) return false;

  static const httpd_uri_t page = {"/", HTTP_GET, managementPageHandler, nullptr};
  static const httpd_uri_t status = {"/status.json", HTTP_GET, managementStatusJsonHandler, nullptr};
  static const httpd_uri_t mode = {"/mode", HTTP_POST, managementPostHandler, nullptr};
  static const httpd_uri_t subnet = {"/subnet", HTTP_POST, managementPostHandler, nullptr};
  static const httpd_uri_t release = {"/release", HTTP_POST, managementPostHandler, nullptr};
  static const httpd_uri_t policy = {"/policy", HTTP_POST, managementPostHandler, nullptr};
  static const httpd_uri_t freq = {"/freq", HTTP_POST, managementPostHandler, nullptr};
  return httpd_register_uri_handler(managementHttps, &page) == ESP_OK &&
         httpd_register_uri_handler(managementHttps, &status) == ESP_OK &&
         httpd_register_uri_handler(managementHttps, &mode) == ESP_OK &&
         httpd_register_uri_handler(managementHttps, &subnet) == ESP_OK &&
         httpd_register_uri_handler(managementHttps, &release) == ESP_OK &&
         httpd_register_uri_handler(managementHttps, &policy) == ESP_OK &&
         httpd_register_uri_handler(managementHttps, &freq) == ESP_OK;
}

static void setupTowerNetwork() {
  char ssid[24];
  snprintf(ssid, sizeof(ssid), "WiFi-tower-%u", static_cast<unsigned>(wifiSubnet));
  WiFi.mode(WIFI_OFF);
  delay(20);
  WiFi.softAPsetHostname(ssid);
  WiFi.mode(WIFI_AP);
  IPAddress address(192, 168, wifiSubnet, 1);
  IPAddress mask(255, 255, 255, 0);
  // Public tower WiFi is deliberately OPEN. ADMIN_PASSWORD protects HTTPS only.
  if (!WiFi.softAPConfig(address, address, mask) ||
      !WiFi.softAP(ssid, nullptr, 1, 0, WIFI_MAX_STATIONS)) {
    console.println(F("WiFi AP setup failed; radio/USB console remain available"));
    return;
  }
  kissTcpServer.begin();
  rnsTcpServer.begin();
  towerNetworkReady = true;
  console.print(F("Open WiFi SSID: ")); console.println(ssid);
  console.print(F("WiFi station association limit: ")); console.println(WIFI_MAX_STATIONS);
  console.print(F("Management HTTPS: https://")); console.println(address);
  console.print(F("Legacy AX.25 KISS-TCP: ")); console.print(address);
  console.print(':'); console.println(KISS_TCP_PORT);
  console.print(F("Reticulum raw-RNS KISS-TCP: ")); console.print(address);
  console.print(':'); console.println(RNS_TCP_PORT);
  console.println(startHttpsManagement() ? F("HTTPS management ready; user admin + node password")
                                         : F("HTTPS management unavailable; KISS services remain active"));
}

static void processManagementActions() {
  const uint8_t action = managementAction;
  if (action == MGMT_NONE) return;
  char argument[48];
  copyText(argument, sizeof(argument), managementArgument);
  managementAction = MGMT_NONE;

  if (action == MGMT_RELEASE_KISS) {
    closeAllTcpClients(F("released from HTTPS management"));
    return;
  }
  if (action == MGMT_SUBNET) {
    if (txBusy || linkState == LINK_TX) {
      console.println(F("HTTPS subnet change refused during radio TX"));
      return;
    }
    char* end = nullptr;
    const long value = strtol(argument, &end, 10);
    if (end == argument || *end != '\0' || value < 0 || value > 255) {
      console.println(F("HTTPS subnet change refused: use 0..255"));
      return;
    }
    wifiSubnet = static_cast<uint8_t>(value);
    reportSaveResult();
    console.println(F("Subnet saved; rebooting and dropping WiFi clients"));
    subnetRestartAt = millis() + 1000UL;
    return;
  }
  if (action == MGMT_POLICY) {
    if (strlen(argument) != 3 || argument[1] != ',' ||
        (argument[0] != '0' && argument[0] != '1') ||
        (argument[2] != '0' && argument[2] != '1')) {
      console.println(F("HTTPS policy change refused: invalid arguments"));
      return;
    }
    changeRnsTransformPolicy(argument[0] == '1', argument[2] == '1', "HTTPS");
    return;
  }
  if (action == MGMT_HAM) {
    char candidate[AX25_CALLSIGN_LEN + 1];
    bool allowCompression = false;
    bool allowEncryption = false;
    if (!parseHamActivationArguments(argument, candidate,
                                     &allowCompression, &allowEncryption)) {
      console.println(F("HTTPS ham activation refused: use CALL [COMPRESSION] [ENCRYPTION]"));
      return;
    }
    activateRegulatoryProfile(REG_MODE_HAM, candidate, allowCompression,
                              allowEncryption, "HTTPS");
    return;
  }
  if (action == MGMT_ISM) {
    activateRegulatoryProfile(REG_MODE_ISM, nullptr, false, false, "HTTPS");
    return;
  }
  if (action == MGMT_HAM_FREQ) {
    if (regulatoryMode != REG_MODE_HAM) {
      console.println(F("HTTPS frequency change refused: ISM frequency is fixed at 434.500 MHz"));
      return;
    }
    uint32_t candidateHz = 0;
    if (!parseFrequencyHz(String(argument), &candidateHz) ||
        !frequencyAllowed(REG_MODE_HAM, candidateHz)) {
      console.println(F("HTTPS frequency refused: ham profile requires 430.000-440.000 MHz"));
      return;
    }
    hamFrequencyHz = candidateHz;
    activeFrequencyHz = candidateHz;
    reportSaveResult();
    console.print(F("HAM frequency set to ")); console.print(activeFrequencyHz);
    console.println(F(" Hz; restarting receiver"));
    if (!startReceiver()) console.println(F("Radio restart failed; TX remains inhibited"));
  }
}

static void acceptTcpClient(WiFiServer& server, uint8_t service) {
  WiFiClient candidate = server.available();
  if (!candidate) return;
  if (stressActive) {
    candidate.stop();
    tcpKissRejectedConnections++;
    console.println(F("KISS connection refused while /stress is active; use /stress STOP first"));
    return;
  }

  int freeIndex = -1;
  for (uint8_t i = 0; i < TCP_KISS_CAPACITY; i++) {
    if (tcpSlots[i].service == TCP_SERVICE_NONE) {
      freeIndex = i;
      break;
    }
  }
  if (freeIndex < 0) {
    candidate.stop();
    tcpKissRejectedConnections++;
    console.println(F("KISS connection refused: all eight bounded client slots are occupied"));
    return;
  }

  TcpKissSlot& slot = tcpSlots[freeIndex];
  slot.client.stop();
  slot.client = candidate;
  slot.client.setNoDelay(true);
  if (!configureTcpKeepalive(slot.client)) {
    console.println(F("WARNING: TCP keepalive setup failed on a client slot"));
  }
  slot.service = service;
  slot.generation++;
  if (slot.generation == 0) slot.generation = 1;
  slot.rnsPolicyAtConnect = service == TCP_SERVICE_RNS ? rnsPolicyGeneration : 0;
  slot.connectedAtMs = millis();
  slot.txDelayUnits = 50;
  slot.persistence = 63;
  slot.slotTimeUnits = 10;
  slot.txTailUnits = 0;
  resetTcpSlotParser(slot);
  clearDiagnosticRadioState();
  console.print(service == TCP_SERVICE_RNS ? F("RNS-KISS client connected in slot ")
                                           : F("Legacy KISS-TCP client connected in slot "));
  console.print(freeIndex);
  console.println(F("; no application idle timeout"));
}

static void serviceTowerNetwork() {
  if (subnetRestartAt && static_cast<int32_t>(millis() - subnetRestartAt) >= 0) ESP.restart();
  processManagementActions();
  if (!towerNetworkReady) return;

  // connected() observes orderly close/reset and lwIP keepalive failure. There
  // is deliberately no KISS-frame inactivity timer: a healthy listener may be
  // silent indefinitely while still acknowledging TCP keepalive in its kernel.
  for (uint8_t i = 0; i < TCP_KISS_CAPACITY; i++) {
    if (tcpSlots[i].service == TCP_SERVICE_RNS &&
        tcpSlots[i].rnsPolicyAtConnect != rnsPolicyGeneration) {
      closeTcpSlot(i, F("stale RNS policy generation"));
      continue;
    }
    if (tcpSlots[i].service != TCP_SERVICE_NONE && !tcpSlots[i].client.connected()) {
      closeTcpSlot(i, F("client disconnected or TCP keepalive failed"));
    }
  }

  acceptTcpClient(kissTcpServer, TCP_SERVICE_LEGACY);
  acceptTcpClient(rnsTcpServer, TCP_SERVICE_RNS);

  // Bound work independently for every slot so a malformed or continuous stream
  // on one connection cannot monopolize radio turnaround or other users.
  for (uint8_t i = 0; i < TCP_KISS_CAPACITY; i++) {
    if (tcpSlots[i].service == TCP_SERVICE_NONE) continue;
    servicePendingTcpKissFrame(i);
    if (tcpSlots[i].service == TCP_SERVICE_NONE || tcpSlots[i].pendingFrame) continue;
    const uint8_t service = tcpSlots[i].service;
    const uint16_t generation = tcpSlots[i].generation;
    uint16_t budget = 768;
    while (tcpSlots[i].service == service && tcpSlots[i].generation == generation &&
           !tcpSlots[i].pendingFrame &&
           tcpSlots[i].client.available() > 0 && budget-- > 0) {
      const int value = tcpSlots[i].client.read();
      if (value < 0) break;
      processTcpKissByte(i, static_cast<uint8_t>(value));
    }
  }
}

static void finishTxAndRestoreReceiver() {
  detachDio1Interrupt();
  delay(2);  // Allow the final bit and PA ramp to clear.
  pinMode(PIN_RADIO_DIO2, INPUT);

  const int16_t state = radio.standby();
  if (state != RADIOLIB_ERR_NONE) {
    printRadioState(F("standby after TX failed: "), state);
  }

  txFramesCompleted++;
  if (stressTxInFlight) {
    stressTxInFlight = false;
    stressCompletedFrames++;
    stressCompletedPayloadBytes += stressPayloadLength;
    stressCompletedAtMs = millis();
    stressNextTxAtMs = stressCompletedAtMs + STRESS_INTERFRAME_GAP_MS;
  }
  linkState = LINK_STARTING;
  console.println(F("TX complete"));

  if (startReceiver()) {
    console.println(F("RX restored"));
  } else {
    console.println(F("RX restore failed; use /restart after checking the radio"));
  }
}

static void abortStuckTx() {
  console.println(F("TX watchdog: DCLK completion not seen; aborting"));
  txTimeouts++;
  txBusy = false;
  txDone = false;
  if (stressTxInFlight) {
    stressTxInFlight = false;
    stressCompletedAtMs = millis();
    stopStress(F("TX watchdog aborted the active run"), false);
  }
  detachDio1Interrupt();
  pinMode(PIN_RADIO_DIO2, INPUT);
  radio.standby();
  linkState = LINK_ERROR;
  if (!startReceiver()) {
    console.println(F("RX recovery after TX watchdog failed"));
  }
}

// =============================================================================
// MODULE 06 — STATUS AND DIAGNOSTICS
// =============================================================================

static const __FlashStringHelper* linkStateName() {
  switch (linkState) {
    case LINK_RX: return F("RX");
    case LINK_TX: return F("TX");
    case LINK_ERROR: return F("ERROR");
    default: return F("STARTING");
  }
}

static const __FlashStringHelper* regulatoryModeName() {
  return (regulatoryMode == REG_MODE_HAM) ? F("HAM (persistent)") : F("ISM");
}

static void printStatus() {
  noInterrupts();
  const uint16_t headSnapshot = bitHead;
  const uint16_t tailSnapshot = bitTail;
  interrupts();
  const uint16_t bufferedBits = (headSnapshot - tailSnapshot) & BIT_RING_MASK;

  console.println(F("--- Stage 7 multi-user KISS/RNS / gateway-policy status ---"));
  console.print(F("USB KISS: ")); console.println(usbKissActive ? F("active") : F("inactive"));
  console.print(F("WiFi SSID / address: WiFi-tower-")); console.print(wifiSubnet);
  console.print(F(" / ")); console.println(towerNetworkReady ? WiFi.softAPIP().toString() : String("unavailable"));
  console.print(F("Legacy AX.25 KISS-TCP port / clients: ")); console.print(KISS_TCP_PORT);
  console.print(F(" / ")); console.println(activeTcpClients(TCP_SERVICE_LEGACY));
  console.print(F("Reticulum raw-RNS KISS-TCP port / clients: ")); console.print(RNS_TCP_PORT);
  console.print(F(" / ")); console.println(activeTcpClients(TCP_SERVICE_RNS));
  console.print(F("KISS-TCP total clients / capacity: ")); console.print(activeTcpClients());
  console.print(F(" / ")); console.println(TCP_KISS_CAPACITY);
  console.println(F("KISS-TCP idle policy: none; TCP keepalive 60 s + 3 x 10 s probes"));
  console.print(F("KISS-TCP rejected / slow-client disconnects: "));
  console.print(tcpKissRejectedConnections); console.print('/'); console.println(tcpSlowClientDisconnects);
  console.print(F("Link state: ")); console.println(linkStateName());
  console.print(F("Regulatory domain: Italy / ")); console.println(regulatoryModeName());
  if (regulatoryMode == REG_MODE_ISM) {
    console.println(F("ISM entry: f2 (legacy label), g3 in ERC/REC 70-03 Oct-2026"));
    console.println(F("ISM range: 434.040-434.790 MHz, fixed 434.500 MHz, 10 mW e.r.p., <=25 kHz occupied BW"));
    console.println(F("ISM duty cycle: no requirement under the selected f2/g3 entry"));
  } else {
    console.println(F("Ham bounds: 430.000-440.000 MHz; licence and band-plan duties remain with operator"));
  }
  console.print(F("Frequency: ")); console.print(activeFrequencyHz); console.println(F(" Hz"));
  console.print(F("Bit rate: ")); console.print(RADIO_BIT_RATE_BPS); console.println(F(" bps"));
  console.print(F("Deviation: ")); console.print(RADIO_FREQ_DEV_HZ); console.println(F(" Hz"));
  console.print(F("Conservative modulation BW: "));
  console.print(CONSERVATIVE_MODULATION_BW_HZ); console.println(F(" Hz"));
  console.print(F("RX bandwidth request: ")); console.print(RADIO_RX_BW_HZ); console.println(F(" Hz"));
  console.println(F("Mode: half-duplex continuous FSK with bit synchronizer"));
  console.print(F("Antenna gain setting: ")); console.print(antennaGainDbiX10 / 10.0f, 1);
  console.println(F(" dBi"));
  console.print(F("Profile conducted limit: "));
  console.print(profileConductedLimitDbmX10() / 10.0f, 1); console.println(F(" dBm"));
  console.print(F("Effective / absolute bench power: ")); console.print(effectiveTxPowerDbm());
  console.print(F(" / ")); console.print(RADIO_BENCH_POWER_DBM);
  console.println(F(" dBm conducted (hard lock)"));
  console.print(F("Source / destination: ")); console.print(sourceCallsign);
  console.print(F(" / ")); console.println(destCallsign);
  console.print(F("Saved ham callsign: "));
  console.println(licensedCallsign[0] ? licensedCallsign : "(not set)");
  console.print(F("Persisted boot mode: "));
  console.println(regulatoryMode == REG_MODE_HAM ? F("HAM") : F("ISM"));
  console.print(F("Active / fixed-ISM frequency: ")); console.print(activeFrequencyHz);
  console.print(F(" / ")); console.println(ISM_FIXED_FREQUENCY_HZ);
  console.print(F("Saved HAM frequency: ")); console.println(hamFrequencyHz);
  printRnsTransformPolicy();
  console.print(F("Latest policy alert: ")); console.println(lastPolicyAlert);
  console.print(F("RNS policy generation / changes / sessions closed / queued drops: "));
  console.print(rnsPolicyGeneration); console.print('/');
  console.print(rnsPolicyChanges); console.print('/');
  console.print(rnsPolicySessionsClosed); console.print('/');
  console.println(rnsPolicyFramesDropped);
  console.println(F("RNS status: raw-packet adapter only; full Reticulum transport not implemented"));
  console.print(F("NVS persistence: ")); console.println(preferencesReady ? F("ready") : F("unavailable"));
  console.print(F("Test message: ")); console.println(testMessage);
  console.print(F("AFC on RX entry: ")); console.println(afcEnabled ? F("on") : F("off"));

  console.print(F("TX queued / started / completed / start failures / timeouts: "));
  console.print(txFramesQueued); console.print('/');
  console.print(txFramesStarted); console.print('/');
  console.print(txFramesCompleted); console.print('/');
  console.print(txStartFailures); console.print('/');
  console.println(txTimeouts);
  console.print(F("TX policy rejections / register faults: "));
  console.print(txPolicyRejections); console.print('/'); console.println(txRegisterFaults);

  console.print(F("DCLK edges / queued bits / dropped bits: "));
  console.print(dclkEdges); console.print('/');
  console.print(bitsQueued); console.print('/');
  console.println(bitsDropped);
  console.print(F("Buffered bits: ")); console.println(bufferedBits);
  console.print(F("HDLC bits / flags / discontinuities: "));
  console.print(hdlcBitsProcessed); console.print('/');
  console.print(flagsSeen); console.print('/');
  console.println(streamDiscontinuities);
  console.print(F("Candidates / completed / FCS good: "));
  console.print(frameCandidates); console.print('/');
  console.print(rxFramesCompleted); console.print('/');
  console.println(framesFcsGood);
  console.print(F("Bad FCS / short / long / unaligned / aborted: "));
  console.print(framesFcsBad); console.print('/');
  console.print(framesTooShort); console.print('/');
  console.print(framesTooLong); console.print('/');
  console.print(framesUnaligned); console.print('/');
  console.println(framesAborted);
  console.print(F("AX.25 frames decoded: ")); console.println(ax25FramesDecoded);
  console.print(F("KISS TX accepted / started, RX delivered: "));
  console.print(kissTxFramesAccepted); console.print('/');
  console.print(kissTxFramesStarted); console.print(F(", "));
  console.println(kissRxFramesDelivered);
  console.print(F("KISS dropped / protocol errors / unsupported: "));
  console.print(kissFramesDropped); console.print('/');
  console.print(kissProtocolErrors); console.print('/');
  console.println(kissUnsupportedCommands);
  console.print(F("KISS source-identity rejections: ")); console.println(kissIdentityRejections);
  console.print(F("KISS queue occupancy / capacity: "));
  console.print(kissTxQueueCount); console.print('/'); console.println(KISS_TX_QUEUE_DEPTH);
  console.print(F("KISS TXDELAY / P / SlotTime / TXTail: "));
  console.print(kissTxDelayUnits); console.print('/');
  console.print(kissPersistence); console.print('/');
  console.print(kissSlotTimeUnits); console.print('/');
  console.println(kissTxTailUnits);
  console.print(F("KISS parameter updates / full-duplex refused: "));
  console.print(kissParameterUpdates); console.print('/');
  console.println(kissFullDuplexRequested ? F("yes") : F("no"));
  console.print(F("BLE KISS ready / connected / RX overflow events / TX queue drops: "));
  console.print(bleKissReady ? F("yes") : F("no")); console.print('/');
  console.print(bleKissConnected ? F("yes") : F("no")); console.print('/');
  console.print(bleKissRxDropped); console.print('/');
  console.println(bleKissTxDropped);
  console.print(F("Free heap bytes: ")); console.println(ESP.getFreeHeap());
  console.print(F("Carrier sense RSSI threshold / hang / current DCD: "));
  console.print(csmaRssiThresholdDbm); console.print('/');
  console.print(csmaHangTimeMs); console.print(F(" ms / "));
  console.println(carrierBusy ? F("busy") : F("clear"));
  console.print(F("CSMA setting persistence: "));
  console.println(csmaRuntimeOverride ? F("runtime-only override")
                                      : F("saved/default"));
  console.print(F("Latest carrier-sense RSSI: "));
  console.print(carrierSenseRssiDbm, 1);
  console.println(F(" dBm"));
  console.print(F("CSMA slot pending: "));
  console.println(csmaSlotScheduled ? F("yes") : F("no"));
  console.print(F("RNS TX accepted / RF packets received / RF deliveries / local deliveries / drops: "));
  console.print(rnsTxFramesAccepted); console.print('/');
  console.print(rnsRxFramesReceived); console.print('/');
  console.print(rnsRxDeliveries); console.print('/');
  console.print(rnsLocalDeliveries); console.print('/');
  console.println(rnsFramesDropped);
  console.print(F("RNS information limit / Reticulum fixed_mtu: "));
  console.print(RNS_MAX_INFO_LEN); console.println(F(" / 500 bytes"));
  console.print(F("Hex dumps: ")); console.println(showHex ? F("on") : F("off"));
  console.print(F("Rejected-frame reports: ")); console.println(showRejections ? F("on") : F("off"));
  console.print(F("Console listen: ")); console.println(listenEnabled ? F("on") : F("off"));
  console.print(F("Console binary / overlong lines rejected: "));
  console.print(consoleBinaryLinesRejected); console.print('/'); console.println(consoleOverlongLinesRejected);
  console.print(F("Diagnostic PING sent / PONG matched / timeouts: "));
  console.print(diagnosticPingsSent); console.print('/');
  console.print(diagnosticPongsReceived); console.print('/'); console.println(diagnosticPingTimeouts);
  console.print(F("Automatic PONG queue drops: ")); console.println(diagnosticAutoPongsDropped);
  printStressStatus(false);
}

static void resetStatistics() {
  if (stressActive) {
    console.println(F("Use /stress STOP before resetting statistics"));
    return;
  }
  if (txBusy || linkState == LINK_TX) {
    console.println(F("Wait for TX completion before resetting statistics"));
    return;
  }

  noInterrupts();
  dclkEdges = 0;
  bitsQueued = 0;
  bitsDropped = 0;
  bitHead = 0;
  bitTail = 0;
  descramblerLfsr = 0;
  previousNrziLevel = 0;
  havePreviousNrziLevel = false;
  streamDiscontinuous = false;
  interrupts();

  hdlcBitsProcessed = 0;
  flagsSeen = 0;
  frameCandidates = 0;
  rxFramesCompleted = 0;
  framesFcsGood = 0;
  framesFcsBad = 0;
  framesTooShort = 0;
  framesTooLong = 0;
  framesUnaligned = 0;
  framesAborted = 0;
  ax25FramesDecoded = 0;
  streamDiscontinuities = 0;
  kissTxFramesAccepted = 0;
  kissTxFramesStarted = 0;
  kissRxFramesDelivered = 0;
  kissFramesDropped = 0;
  kissProtocolErrors = 0;
  kissUnsupportedCommands = 0;
  kissIdentityRejections = 0;
  kissParameterUpdates = 0;
  bleKissRxDropped = 0;
  bleKissTxDropped = 0;
  tcpKissRejectedConnections = 0;
  tcpSlowClientDisconnects = 0;
  rnsTxFramesAccepted = 0;
  rnsRxFramesReceived = 0;
  rnsRxDeliveries = 0;
  rnsLocalDeliveries = 0;
  rnsFramesDropped = 0;
  stressRunId = 0;
  stressNextSequence = 1;
  stressRequestedFrames = 0;
  stressStartedFrames = 0;
  stressCompletedFrames = 0;
  stressStartFailures = 0;
  stressStartedAtMs = 0;
  stressCompletedAtMs = 0;
  stressNextTxAtMs = 0;
  stressCompletedPayloadBytes = 0;
  stressPayloadLength = 0;
  stressUnlimited = false;
  stressStopRequested = false;
  stressTxInFlight = false;
  stressRxHaveRun = false;
  stressRxRunId = 0;
  stressRxSource[0] = '\0';
  stressRxExpectedSequence = 1;
  stressRxReceived = 0;
  stressRxGaps = 0;
  stressRxDuplicates = 0;
  stressRxOutOfOrder = 0;
  stressRxPayloadErrors = 0;
  stressRxPayloadBytes = 0;
  stressRxStartedAtMs = 0;
  stressRxLastAtMs = 0;
  stressRxLastRssi = 0.0f;
  memset(stressRxWindowSequences, 0, sizeof(stressRxWindowSequences));
  clearKissTxQueue();
  resetKissParser();
  txFramesQueued = 0;
  txFramesStarted = 0;
  txFramesCompleted = 0;
  txStartFailures = 0;
  txTimeouts = 0;
  resetHdlcDecoder();
  console.println(F("Statistics and decoder state reset"));
}

static void printRssi() {
  const uint8_t raw = readRadioRegister(REG_RSSI_VALUE);
  console.print(F("RSSI register=0x"));
  console.print(raw, HEX);
  console.print(F(", approximately "));
  console.print(-0.5f * raw, 1);
  console.println(F(" dBm"));
}

static void printFei() {
  uint8_t control = afcEnabled ? 0x0C : 0x00;
  writeRadioRegister(REG_AFC_FEI, control | 0x20);  // FeiStart.
  delay(2);
  const int16_t raw = static_cast<int16_t>(
      (static_cast<uint16_t>(readRadioRegister(REG_FEI_MSB)) << 8) |
      readRadioRegister(REG_FEI_LSB));
  console.print(F("FEI raw="));
  console.print(raw);
  console.print(F(", magnitude="));
  console.print(raw * RFM69_FSTEP_HZ, 1);
  console.println(F(" Hz"));
  console.println(F("Meaningful only while a suitable carrier is being received"));
}

static void printRegisters() {
  const uint16_t bitrateRaw =
      (static_cast<uint16_t>(readRadioRegister(REG_BITRATE_MSB)) << 8) |
      readRadioRegister(REG_BITRATE_LSB);
  const uint16_t fdevRaw =
      ((static_cast<uint16_t>(readRadioRegister(REG_FDEV_MSB) & 0x3F) << 8) |
       readRadioRegister(REG_FDEV_LSB));
  const uint32_t frfRaw =
      (static_cast<uint32_t>(readRadioRegister(REG_FRF_MSB)) << 16) |
      (static_cast<uint32_t>(readRadioRegister(REG_FRF_MID)) << 8) |
      readRadioRegister(REG_FRF_LSB);
  const int16_t afcRaw = static_cast<int16_t>(
      (static_cast<uint16_t>(readRadioRegister(REG_AFC_MSB)) << 8) |
      readRadioRegister(REG_AFC_LSB));
  const int16_t feiRaw = static_cast<int16_t>(
      (static_cast<uint16_t>(readRadioRegister(REG_FEI_MSB)) << 8) |
      readRadioRegister(REG_FEI_LSB));

  console.println(F("--- RFM69 registers ---"));
  console.print(F("Version: 0x")); console.println(readRadioRegister(REG_VERSION), HEX);
  console.print(F("OpMode: 0x")); console.println(readRadioRegister(REG_OP_MODE), HEX);
  console.print(F("PaLevel / TestPA1 / TestPA2: 0x"));
  console.print(readRadioRegister(REG_PA_LEVEL), HEX);
  console.print(F(" / 0x")); console.print(readRadioRegister(REG_TEST_PA1), HEX);
  console.print(F(" / 0x")); console.println(readRadioRegister(REG_TEST_PA2), HEX);
  console.print(F("DataModul: 0x")); console.println(readRadioRegister(REG_DATA_MODUL), HEX);
  console.print(F("DioMapping1: 0x")); console.println(readRadioRegister(REG_DIO_MAPPING_1), HEX);
  console.print(F("RxBw / AfcBw: 0x")); console.print(readRadioRegister(REG_RX_BW), HEX);
  console.print(F(" / 0x")); console.println(readRadioRegister(REG_AFC_BW), HEX);
  console.print(F("AfcCtrl / AfcFei: 0x")); console.print(readRadioRegister(REG_AFC_CTRL), HEX);
  console.print(F(" / 0x")); console.println(readRadioRegister(REG_AFC_FEI), HEX);
  console.print(F("FRF raw=0x")); console.print(frfRaw, HEX);
  console.print(F(", frequency=")); console.print(frfRaw * RFM69_FSTEP_HZ, 1);
  console.println(F(" Hz"));
  console.print(F("BitRate raw=0x")); console.print(bitrateRaw, HEX);
  console.print(F(", rate="));
  console.print(bitrateRaw ? (32000000.0f / bitrateRaw) : 0.0f, 1);
  console.println(F(" bps"));
  console.print(F("FDev raw=0x")); console.print(fdevRaw, HEX);
  console.print(F(", deviation=")); console.print(fdevRaw * RFM69_FSTEP_HZ, 1);
  console.println(F(" Hz"));
  console.print(F("AFC raw=")); console.print(afcRaw);
  console.print(F(" (")); console.print(afcRaw * RFM69_FSTEP_HZ, 1);
  console.println(F(" Hz)"));
  console.print(F("Last FEI raw=")); console.print(feiRaw);
  console.print(F(" (")); console.print(feiRaw * RFM69_FSTEP_HZ, 1);
  console.println(F(" Hz)"));
}

// =============================================================================
// MODULE 06 — OPERATOR CONSOLE, COMMANDS AND DIAGNOSTICS
// =============================================================================

static bool rejectCommandDuringTx() {
  if (txBusy || linkState == LINK_TX) {
    console.println(F("Command unavailable during TX; wait for RX restoration"));
    return true;
  }
  return false;
}

static bool parseFrequencyHz(const String& text, uint32_t* frequencyHz) {
  if (frequencyHz == nullptr) return false;
  String value = text;
  value.trim();
  if (value.length() == 0) return false;

  char buffer[32];
  if (value.length() >= sizeof(buffer)) return false;
  value.toCharArray(buffer, sizeof(buffer));
  char* end = nullptr;
  const double parsed = strtod(buffer, &end);
  if (end == buffer || *end != '\0' || parsed <= 0.0) return false;

  // Accept MHz (430.000), kHz (430000) or Hz (430000000): below 10,000 the
  // value is MHz, then kHz up to 1,000,000, otherwise Hz.
  double hertz = parsed;
  if (parsed < 10000.0) {
    hertz = parsed * 1000000.0;
  } else if (parsed < 1000000.0) {
    hertz = parsed * 1000.0;
  }
  if (hertz < 1000000.0 || hertz > 1000000000.0) return false;
  // Reject sub-Hz fractions (for example 430.1234567 MHz) so every accepted
  // value round-trips exactly as a whole number of hertz.
  const double whole = static_cast<double>(static_cast<uint32_t>(hertz));
  if (hertz - whole > 0.000001) return false;
  *frequencyHz = static_cast<uint32_t>(hertz + 0.5);
  return true;
}

static void reportSaveResult() {
  if (!saveConfiguration()) {
    console.println(F("Warning: NVS write unavailable; setting is session-only"));
  }
}

static void printHelp() {
  console.println(F("Commands:"));
  console.println(F("  /help          show this help"));
  console.println(F("  /status        show link state, configuration, and counters"));
  console.println(F("  /kiss          enter binary USB KISS mode (C0 FF C0 returns here)"));
  console.println(F("  /csma          show carrier-sense configuration"));
  console.println(F("  /csma DBM MS   set RSSI threshold (-120..-40 dBm) and hang (0..2000 ms)"));
  console.println(F("  /csma volatile DBM MS  temporary setting; lost on reboot"));
  console.println(F("  KISS-TCP 8001  multi-user complete AX.25 without FCS, max 256 info"));
  console.println(F("  RNS-TCP 8002   multi-user raw Reticulum KISS, fixed_mtu=500"));
  console.println(F("  /release       disconnect all TCP KISS clients; USB KISS is unaffected"));
  console.println(F("  Management     https://192.168.<subnet>.1/ user admin + node password"));
  console.println(F("  /stress TO CALL BAND COUNT|UNLIMIT  directed 256-byte link test"));
  console.println(F("  /stress TO CALL AMOUNT BYTES COUNT|UNLIMIT  BYTES=16..256"));
  console.println(F("  Stress target is mandatory and cannot be CQ; saved /dst is not used"));
  console.println(F("  /stress STOP | STATUS | RESULT  stop cleanly / show live / show result"));
  console.println(F("  /tx            send the configured test message"));
  console.println(F("  /ping CALL     send PING to CALL without changing saved /dst"));
  console.println(F("  /ping everyone send PING to CQ; collect jittered PONGs for 15 s"));
  console.println(F("  /ping cancel   stop waiting for the current diagnostic PING"));
  console.println(F("  /listen [on|off] show/hide valid RX frames on this USB console"));
  console.println(F("  /src CALL      set AX.25 source identity for the active profile"));
  console.println(F("  /dst CALL      set AX.25 destination address, 1..6 A-Z/0-9"));
  console.println(F("  /msg TEXT      set test payload, max 256 bytes"));
  console.println(F("  /ism           clear saved licence and persisted mode; return to ISM"));
  console.println(F("  /ham CALL [COMPRESSION] [ENCRYPTION]  persist licensed HAM profile; omitted options OFF"));
  console.println(F("  /policy        show active RNS permissions, alert and teardown counters"));
  console.println(F("  Policy flags   permissions only; V7 does not transform raw RNS payloads"));
  console.println(F("  /freq VALUE    HAM only (MHz or Hz), 430.000-440.000; ISM fixed 434.500"));
  console.println(F("  /antgain DBI   set antenna gain (-10.0..12.0), used for e.r.p. limit"));
  console.println(F("  /factoryreset CONFIRM  erase saved setup and reboot into ISM"));
  console.println(F("  /restart       cleanly restart continuous-mode reception"));
  console.println(F("  /reset         clear counters and decoder state"));
  console.println(F("  /hex           toggle received-frame hex dumps"));
  console.println(F("  /verbose       toggle rejected-frame reports"));
  console.println(F("  Console PING/PONG auto-reply runs only when no KISS host owns TX"));
  console.println(F("  /rssi          read current RFM69 RSSI"));
  console.println(F("  /fei           trigger a frequency-error measurement"));
  console.println(F("  /regs          dump important RFM69 registers"));
  console.println(F("  /afc on        enable AFC on RX entry and restart RX"));
  console.println(F("  /afc off       disable AFC and restart RX (baseline)"));
  console.println(F("  any other line  send that text as one AX.25 UI frame"));
  console.println(F("KISS: port 0, AX.25 without FCS, 12-frame TX queue with input backpressure"));
  console.println(F("KISS source callsign must match active /src identity; SSID is free"));
  console.println(F("KISS TXDELAY/TXTail and P/SlotTime drive half-duplex p-persistent CSMA"));
  console.println(F("BLE GATT KISS: SAR-RFM69; use the same service UUIDs as index.html"));
  console.println(F("Half duplex: reception is paused during each transmission"));
  console.println(F("Power is fixed at -2 dBm by the bench hardware lock"));
}

static bool parseStressNumber(const String& text, uint32_t* value) {
  String token = text;
  token.trim();
  if (token.length() == 0 || token.length() > 10) return false;
  char buffer[16];
  token.toCharArray(buffer, sizeof(buffer));
  for (size_t i = 0; buffer[i]; i++) {
    if (!isdigit(static_cast<unsigned char>(buffer[i]))) return false;
  }
  char* end = nullptr;
  const unsigned long long parsed = strtoull(buffer, &end, 10);
  if (end == buffer || *end != '\0' || parsed > 0xFFFFFFFFULL) return false;
  *value = static_cast<uint32_t>(parsed);
  return true;
}

static bool parseStressFrameCount(const String& text, uint32_t* count, bool* unlimited) {
  String token = text;
  token.trim();
  *unlimited = token.equalsIgnoreCase("UNLIMIT");
  if (*unlimited) {
    *count = 0;
    return true;
  }
  return parseStressNumber(token, count) && *count > 0;
}

static void printStressUsage() {
  console.println(F("Usage: /stress TO CALL BAND COUNT|UNLIMIT"));
  console.println(F("       /stress TO CALL AMOUNT BYTES COUNT|UNLIMIT"));
  console.println(F("       /stress STOP | STATUS | RESULT"));
  console.println(F("Examples: /stress TO N0CALL BAND 100"));
  console.println(F("          /stress TO N0CALL AMOUNT 50 UNLIMIT"));
}

static void handleStressCommand(const String& line) {
  if (line.equalsIgnoreCase("/stress STOP")) {
    if (stressActive) stopStress(F("operator STOP"), true);
    else console.println(F("No stress sender run is active"));
    return;
  }
  if (line.equalsIgnoreCase("/stress STATUS")) {
    printStressStatus(false);
    return;
  }
  if (line.equalsIgnoreCase("/stress RESULT")) {
    printStressStatus(true);
    return;
  }
  if (!line.startsWith("/stress ")) {
    printStressUsage();
    return;
  }

  String arguments = line.substring(8);
  arguments.trim();
  const int toSeparator = arguments.indexOf(' ');
  if (toSeparator < 0 || !arguments.substring(0, toSeparator).equalsIgnoreCase("TO")) {
    console.println(F("Directed stress requires TO CALL; the old broadcast syntax is disabled"));
    printStressUsage();
    return;
  }

  String targetAndMode = arguments.substring(toSeparator + 1);
  targetAndMode.trim();
  const int targetSeparator = targetAndMode.indexOf(' ');
  if (targetSeparator < 0) {
    console.println(F("Missing target or stress mode"));
    printStressUsage();
    return;
  }

  char target[AX25_CALLSIGN_LEN + 1];
  const String targetText = targetAndMode.substring(0, targetSeparator);
  if (!normalizeCallsign(targetText.c_str(), target) || strcmp(target, "CQ") == 0) {
    console.println(F("Invalid stress target: use one specific callsign, not CQ/broadcast"));
    return;
  }

  String modeArguments = targetAndMode.substring(targetSeparator + 1);
  modeArguments.trim();
  const int modeSeparator = modeArguments.indexOf(' ');
  if (modeSeparator < 0) {
    console.println(F("Missing stress byte count or frame count"));
    printStressUsage();
    return;
  }
  const String kind = modeArguments.substring(0, modeSeparator);
  String rest = modeArguments.substring(modeSeparator + 1);
  rest.trim();

  if (kind.equalsIgnoreCase("BAND")) {
    uint32_t count = 0;
    bool unlimited = false;
    if (!parseStressFrameCount(rest, &count, &unlimited)) {
      console.println(F("Invalid BAND count: use a positive frame count or UNLIMIT"));
      return;
    }
    startStress(target, LEGACY_AX25_MAX_INFO_LEN, count, unlimited);
    return;
  }

  if (kind.equalsIgnoreCase("AMOUNT")) {
    const int countSeparator = rest.indexOf(' ');
    if (countSeparator < 0) {
      console.println(F("AMOUNT requires BYTES and COUNT: /stress TO CALL AMOUNT 50 100"));
      return;
    }
    uint32_t bytes = 0;
    uint32_t count = 0;
    bool unlimited = false;
    if (!parseStressNumber(rest.substring(0, countSeparator), &bytes) ||
        bytes < STRESS_HEADER_BYTES || bytes > LEGACY_AX25_MAX_INFO_LEN ||
        !parseStressFrameCount(rest.substring(countSeparator + 1), &count, &unlimited)) {
      console.println(F("AMOUNT refused: BYTES=16..256 and COUNT>0 or UNLIMIT"));
      return;
    }
    startStress(target, static_cast<uint16_t>(bytes), count, unlimited);
    return;
  }

  console.println(F("Unknown stress mode: use BAND or AMOUNT"));
}

static void handleCommand(String line) {
  line.trim();
  if (line.length() == 0) return;

  if (!line.startsWith("/")) {
    if (line.length() > LEGACY_AX25_MAX_INFO_LEN) {
      console.println(F("Message truncated to 256 bytes"));
      line = line.substring(0, LEGACY_AX25_MAX_INFO_LEN);
    }
    sendUiMessage(line.c_str());
    return;
  }

  if (line.equalsIgnoreCase("/help")) {
    printHelp();
    return;
  }
  if (line.equalsIgnoreCase("/status") || line.equalsIgnoreCase("/regulatory")) {
    printStatus();
    return;
  }
  if (line.equalsIgnoreCase("/stress") || line.startsWith("/stress ")) {
    handleStressCommand(line);
    return;
  }
  if (line.equalsIgnoreCase("/kiss")) {
    if (rejectCommandDuringTx()) return;
    if (stressActive) {
      console.println(F("USB KISS is unavailable during stress; use /stress STOP first"));
      return;
    }
    enterUsbKissMode();
    return;
  }
  if (line.equalsIgnoreCase("/release")) {
    if (activeTcpClients() > 0) closeAllTcpClients(F("released from local USB console"));
    else console.println(F("No KISS-TCP clients to release"));
    return;
  }

  // Local operator command only; never an over-the-air data command.
  if (line.equalsIgnoreCase("/ham") || line.startsWith("/ham ") ||
      line.startsWith("/ham=")) {
    if (rejectCommandDuringTx()) return;
    if (line.startsWith("/ham=")) {
      console.println(F("Legacy /ham= syntax is disabled; use /ham CALL [COMPRESSION] [ENCRYPTION]"));
      return;
    }
    char candidate[AX25_CALLSIGN_LEN + 1];
    bool allowCompression = false;
    bool allowEncryption = false;
    if (!parseHamActivationArguments(line.substring(4), candidate,
                                     &allowCompression, &allowEncryption)) {
      console.println(F("Usage: /ham CALL [COMPRESSION] [ENCRYPTION]"));
      console.println(F("CALL is mandatory; options are order-independent; omitted options are OFF"));
      return;
    }
    activateRegulatoryProfile(REG_MODE_HAM, candidate, allowCompression,
                              allowEncryption, "CONSOLE");
    return;
  }

  if (line.equalsIgnoreCase("/ism")) {
    if (rejectCommandDuringTx()) return;
    activateRegulatoryProfile(REG_MODE_ISM, nullptr, false, false, "CONSOLE");
    return;
  }

  if (line.equalsIgnoreCase("/policy")) {
    console.print(F("Latest alert: ")); console.println(lastPolicyAlert);
    printRnsTransformPolicy();
    console.print(F("Policy generation / changes / RNS sessions closed / queued RNS drops: "));
    console.print(rnsPolicyGeneration); console.print('/');
    console.print(rnsPolicyChanges); console.print('/');
    console.print(rnsPolicySessionsClosed); console.print('/');
    console.println(rnsPolicyFramesDropped);
    return;
  }

  if (line.startsWith("/freq ")) {
    if (rejectCommandDuringTx()) return;
    if (regulatoryMode == REG_MODE_ISM) {
      console.println(F("Frequency refused: ISM is fixed at 434.500 MHz and cannot be changed"));
      return;
    }
    uint32_t candidateHz = 0;
    if (!parseFrequencyHz(line.substring(6), &candidateHz) ||
        !frequencyAllowed(REG_MODE_HAM, candidateHz)) {
      console.println(F("Frequency refused: ham profile requires 430.000-440.000 MHz"));
      return;
    }
    activeFrequencyHz = candidateHz;
    hamFrequencyHz = candidateHz;
    reportSaveResult();
    console.print(F("Frequency set to ")); console.print(activeFrequencyHz);
    console.println(F(" Hz; restarting receiver"));
    if (!startReceiver()) console.println(F("Radio restart failed; TX remains inhibited"));
    return;
  }

  if (line.startsWith("/antgain ")) {
    String value = line.substring(9);
    value.trim();
    char buffer[24];
    if (value.length() == 0 || value.length() >= sizeof(buffer)) {
      console.println(F("Invalid antenna gain"));
      return;
    }
    value.toCharArray(buffer, sizeof(buffer));
    char* end = nullptr;
    const double parsed = strtod(buffer, &end);
    if (end == buffer || *end != '\0' || parsed < -10.0 || parsed > 12.0) {
      console.println(F("Antenna gain must be -10.0..12.0 dBi for this bench build"));
      return;
    }
    antennaGainDbiX10 = static_cast<int16_t>(
        parsed >= 0.0 ? parsed * 10.0 + 0.5 : parsed * 10.0 - 0.5);
    reportSaveResult();
    console.print(F("Antenna gain saved: ")); console.print(antennaGainDbiX10 / 10.0f, 1);
    console.println(F(" dBi; effective power remains -2 dBm"));
    return;
  }

  if (line.equalsIgnoreCase("/factoryreset CONFIRM")) {
    if (rejectCommandDuringTx()) return;
    if (!preferencesReady || !preferences.clear()) {
      console.println(F("Factory reset failed: NVS was not erased; setup unchanged"));
      return;
    }
    console.println(F("Saved setup erased; rebooting into default ISM mode"));
    Serial.flush();
    delay(100);
    ESP.restart();
    return;
  }

  if (line.equalsIgnoreCase("/tx")) {
    sendUiMessage(testMessage);
    return;
  }
  if (line.equalsIgnoreCase("/ping")) {
    console.println(F("Usage: /ping CALL, /ping everyone, or /ping cancel"));
    return;
  }
  if (line.startsWith("/ping ")) {
    String value = line.substring(6);
    value.trim();
    if (value.equalsIgnoreCase("cancel")) {
      diagnosticPingPending = false;
      diagnosticPingReplyCount = 0;
      console.println(F("Diagnostic ping wait cancelled"));
      return;
    }
    if (value.equalsIgnoreCase("everyone")) {
      startDiagnosticPing("CQ", true);
      return;
    }
    char candidate[AX25_CALLSIGN_LEN + 1];
    if (!normalizeCallsign(value.c_str(), candidate)) {
      console.println(F("Invalid ping destination: use 1..6 letters/digits"));
      return;
    }
    startDiagnosticPing(candidate, false);
    return;
  }
  if (line.equalsIgnoreCase("/restart") || line.equalsIgnoreCase("/rx")) {
    if (rejectCommandDuringTx()) return;
    console.println(startReceiver() ? F("Receiver restarted") : F("Receiver restart failed"));
    return;
  }
  if (line.equalsIgnoreCase("/reset")) {
    resetStatistics();
    return;
  }
  if (line.equalsIgnoreCase("/hex")) {
    showHex = !showHex;
    console.print(F("Hex dumps: "));
    console.println(showHex ? F("on") : F("off"));
    return;
  }
  if (line.equalsIgnoreCase("/verbose")) {
    showRejections = !showRejections;
    console.print(F("Rejected-frame reports: "));
    console.println(showRejections ? F("on") : F("off"));
    return;
  }
  if (line.equalsIgnoreCase("/listen")) {
    listenEnabled = !listenEnabled;
    console.print(F("Console listen: "));
    console.println(listenEnabled ? F("on") : F("off"));
    return;
  }
  if (line.equalsIgnoreCase("/listen on") || line.equalsIgnoreCase("/listen off")) {
    listenEnabled = line.equalsIgnoreCase("/listen on");
    console.print(F("Console listen: "));
    console.println(listenEnabled ? F("on") : F("off"));
    return;
  }
  if (line.equalsIgnoreCase("/csma")) {
    console.print(F("P-persistent CSMA active; RSSI threshold="));
    console.print(csmaRssiThresholdDbm);
    console.print(F(" dBm, carrier hang="));
    console.print(csmaHangTimeMs);
    console.print(F(" ms, channel="));
    console.print(carrierBusy ? F("busy") : F("clear"));
    console.print(F(", latest RSSI="));
    console.print(carrierSenseRssiDbm, 1);
    console.println(F(" dBm"));
    console.print(F("Setting persistence: "));
    console.println(csmaRuntimeOverride ? F("runtime-only override")
                                        : F("saved/default"));
    console.print(F("USB KISS P/SlotTime="));
    console.print(kissPersistence);
    console.print('/');
    console.print(kissSlotTimeUnits);
    console.println(F(" (SlotTime units are 10 ms)"));
    console.println(F("TCP and BLE hosts retain their own standard KISS P/SlotTime values"));
    console.println(F("CSMA monitor reports RSSI and queued frames to serial every 2 seconds"));
    return;
  }
  if (line.startsWith("/csma ")) {
    String arguments = line.substring(6);
    arguments.trim();
    const bool runtimeOnly =
        arguments.length() > 9 &&
        arguments.substring(0, 8).equalsIgnoreCase("volatile") &&
        arguments.charAt(8) == ' ';
    if (runtimeOnly) {
      arguments = arguments.substring(9);
      arguments.trim();
    }
    const int separator = arguments.indexOf(' ');
    if (separator <= 0) {
      console.println(F("Usage: /csma [volatile] RSSI_DBM HANG_MS (threshold -120..-40, hang 0..2000)"));
      return;
    }
    String thresholdText = arguments.substring(0, separator);
    String hangText = arguments.substring(separator + 1);
    thresholdText.trim();
    hangText.trim();
    char thresholdBuffer[12];
    char hangBuffer[12];
    if (thresholdText.length() == 0 || thresholdText.length() >= sizeof(thresholdBuffer) ||
        hangText.length() == 0 || hangText.length() >= sizeof(hangBuffer)) {
      console.println(F("Invalid CSMA values; use /csma [volatile] RSSI_DBM HANG_MS"));
      return;
    }
    thresholdText.toCharArray(thresholdBuffer, sizeof(thresholdBuffer));
    hangText.toCharArray(hangBuffer, sizeof(hangBuffer));
    char* thresholdEnd = nullptr;
    char* hangEnd = nullptr;
    const long threshold = strtol(thresholdBuffer, &thresholdEnd, 10);
    const long hang = strtol(hangBuffer, &hangEnd, 10);
    if (thresholdEnd == thresholdBuffer || *thresholdEnd != '\0' ||
        hangEnd == hangBuffer || *hangEnd != '\0' ||
        threshold < -120 || threshold > -40 || hang < 0 || hang > 2000) {
      console.println(F("CSMA threshold must be -120..-40 dBm and hang 0..2000 ms"));
      return;
    }
    csmaRssiThresholdDbm = static_cast<int16_t>(threshold);
    csmaHangTimeMs = static_cast<uint16_t>(hang);
    carrierBusy = false;
    carrierBusySamples = 0;
    carrierBusyUntilMs = 0;
    csmaSlotScheduled = false;
    if (runtimeOnly) {
      csmaRuntimeOverride = true;
    } else if (saveConfiguration()) {
      csmaRuntimeOverride = false;
    } else {
      csmaRuntimeOverride = true;
    }
    console.print(F("CSMA carrier sense "));
    console.print(runtimeOnly ? F("set for this session only: ")
                              : (csmaRuntimeOverride ? F("set for this session only (NVS unavailable): ")
                                                     : F("saved: ")));
    console.print(csmaRssiThresholdDbm);
    console.print(F(" dBm threshold, "));
    console.print(csmaHangTimeMs);
    console.println(F(" ms hang"));
    return;
  }
  if (line.equalsIgnoreCase("/rssi")) {
    if (rejectCommandDuringTx()) return;
    printRssi();
    return;
  }
  if (line.equalsIgnoreCase("/fei")) {
    if (rejectCommandDuringTx()) return;
    printFei();
    return;
  }
  if (line.equalsIgnoreCase("/regs")) {
    if (rejectCommandDuringTx()) return;
    printRegisters();
    return;
  }
  if (line.equalsIgnoreCase("/afc on")) {
    if (rejectCommandDuringTx()) return;
    afcEnabled = true;
    reportSaveResult();
    console.println(startReceiver() ? F("AFC enabled; receiver restarted")
                                   : F("AFC enabled, but receiver restart failed"));
    return;
  }
  if (line.equalsIgnoreCase("/afc off")) {
    if (rejectCommandDuringTx()) return;
    afcEnabled = false;
    reportSaveResult();
    console.println(startReceiver() ? F("AFC disabled; receiver restarted")
                                   : F("AFC disabled, but receiver restart failed"));
    return;
  }

  if (line.startsWith("/src ")) {
    char candidate[AX25_CALLSIGN_LEN + 1];
    String value = line.substring(5);
    value.trim();
    if (normalizeCallsign(value.c_str(), candidate)) {
      copyText(sourceCallsign, sizeof(sourceCallsign), candidate);
      if (regulatoryMode == REG_MODE_HAM) {
        copyText(licensedCallsign, sizeof(licensedCallsign), candidate);
      } else {
        copyText(ismNodeId, sizeof(ismNodeId), candidate);
      }
      reportSaveResult();
      console.print(F("Source set and saved for this profile: "));
      console.println(sourceCallsign);
    } else {
      console.println(F("Invalid source address: use 1..6 letters/digits"));
    }
    return;
  }

  if (line.startsWith("/dst ")) {
    char candidate[AX25_CALLSIGN_LEN + 1];
    String value = line.substring(5);
    value.trim();
    if (normalizeCallsign(value.c_str(), candidate)) {
      copyText(destCallsign, sizeof(destCallsign), candidate);
      reportSaveResult();
      console.print(F("Destination set to "));
      console.println(destCallsign);
    } else {
      console.println(F("Invalid destination address: use 1..6 letters/digits"));
    }
    return;
  }

  if (line.startsWith("/msg ")) {
    String value = line.substring(5);
    value.trim();
    if (value.length() == 0 || value.length() > LEGACY_AX25_MAX_INFO_LEN) {
      console.println(F("Invalid message length: use 1..256 bytes"));
      return;
    }
    copyText(testMessage, sizeof(testMessage), value.c_str());
    reportSaveResult();
    console.print(F("Test message set to: "));
    console.println(testMessage);
    return;
  }

  console.println(F("Unknown command. Use /help"));
}

// Console accepts printable ASCII plus ordinary backspace editing. Any other
// control/binary byte poisons the complete line until CR/LF. This latching
// behavior is essential: individual later printable bytes must never resurrect
// an accidental binary sequence into a command or over-the-air text message.
static String serialLine;
static bool consoleLineBinaryRejected = false;
static bool consoleLineOverlong = false;

static void resetConsoleInputLine() {
  serialLine = "";
  consoleLineBinaryRejected = false;
  consoleLineOverlong = false;
}

static void processConsoleInputByte(uint8_t value) {
  if (value == '\r' || value == '\n') {
    if (consoleLineBinaryRejected) {
      console.println(F("Binary/non-printable console line discarded; no RF transmission"));
    } else if (consoleLineOverlong) {
      console.println(F("Overlong console line discarded; no RF transmission"));
    } else {
      handleCommand(serialLine);
    }
    resetConsoleInputLine();
    return;
  }

  if (consoleLineBinaryRejected || consoleLineOverlong) return;

  if (value == 0x08 || value == 0x7F) {  // Terminal backspace/delete editing.
    if (serialLine.length() > 0) serialLine.remove(serialLine.length() - 1);
    return;
  }
  if (value < 0x20 || value > 0x7E) {
    serialLine = "";
    consoleLineBinaryRejected = true;
    consoleBinaryLinesRejected++;
    return;
  }
  if (serialLine.length() >= 320) {
    serialLine = "";
    consoleLineOverlong = true;
    consoleOverlongLinesRejected++;
    return;
  }
  serialLine += static_cast<char>(value);
}

// =============================================================================
// MODULE 08 — ARDUINO ENTRY POINTS
// =============================================================================

void setup() {
  // Courtesy phase for a host still connected at 9600 baud.
  Serial.begin(9600);
  delay(50);
  console.println();
  console.println(F("SWITCH TO 115200"));
  Serial.flush();

  const uint32_t hintStart = millis();
  while (millis() - hintStart < 2000) {
    if (Serial.available() > 0) {
      while (Serial.available() > 0) Serial.read();
      break;
    }
    delay(10);
  }

  Serial.begin(115200);
  delay(50);
  const uint32_t serialWaitStart = millis();
  while (!Serial && (millis() - serialWaitStart < 2000)) {
    delay(10);
  }

  console.println();
  console.println(F("ESP32-C3 + RFM69HCW - V7 GATEWAY POLICY BENCH CANDIDATE"));
  console.println(F("9600 AX.25 / G3RUH half-duplex with USB, legacy KISS and raw-RNS KISS"));
  console.println(F("Independent policy foundation; full Reticulum transport is not implemented"));
  console.println(F("RF baseline: 9600 bps, 4.8 kHz deviation, Gaussian BT=0.5"));
  console.println(F("HARD BENCH LOCK: -2 dBm maximum conducted power in every mode"));
  loadConfiguration();
  console.print(F("Boot mode: "));
  console.println(regulatoryModeName());
  console.print(F("Boot identity: ")); console.println(sourceCallsign);
  console.print(F("ISM node ID: ")); console.println(ismNodeId);
  console.print(F("Frequency: ")); console.print(activeFrequencyHz); console.println(F(" Hz"));
  printRnsTransformPolicy();

  pinMode(PIN_RADIO_DIO1, INPUT);
  pinMode(PIN_RADIO_DIO2, INPUT);
  SPI.begin(PIN_RADIO_SCK, PIN_RADIO_MISO, PIN_RADIO_MOSI, PIN_RADIO_NSS);

  ConfigFSK_t radioConfig;
  radioConfig.frequency = activeFrequencyHz;
  radioConfig.bitRate = RADIO_BIT_RATE_BPS;
  radioConfig.frequencyDeviation = RADIO_FREQ_DEV_HZ;
  radioConfig.receiverBandwidth = RADIO_RX_BW_HZ;
  radioConfig.power = effectiveTxPowerDbm();
  radioConfig.preambleLength = 16;

  int16_t state = radio.begin(radioConfig);
  if (state != RADIOLIB_ERR_NONE) {
    linkState = LINK_ERROR;
    printRadioState(F("Radio init failed: "), state);
    while (true) delay(1000);
  }

  state = radio.setPromiscuousMode(true);
  printRadioState(F("setPromiscuousMode: "), state);
  state = radio.setDataShaping(RADIOLIB_SHAPING_0_5);
  printRadioState(F("setDataShaping: "), state);
  state = radio.setOutputPower(effectiveTxPowerDbm(), true);
  printRadioState(F("setOutputPower: "), state);
  if (state != RADIOLIB_ERR_NONE || !applyActiveRadioPolicy(false)) {
    linkState = LINK_ERROR;
    console.println(F("Regulatory/radio verification failed during setup. Halting"));
    while (true) delay(1000);
  }

  if (!startReceiver()) {
    console.println(F("Unable to start receiver. Halting"));
    while (true) delay(1000);
  }

  console.print(F("Receiver running in "));
  console.print(regulatoryModeName());
  console.println(F(" mode; configuration persistence is active"));
  setupTowerNetwork();
  initializeBleKiss();
  console.print(F("Free heap after networking/BLE init: "));
  console.println(ESP.getFreeHeap());
  console.println(F("Type /help for commands, /ping CALL or /ping everyone, /listen, /kiss"));
  console.println(F("Plain printable-ASCII text is transmitted; binary console lines are rejected"));
}

void loop() {
  serviceBleKissInput();
  servicePendingUsbKissFrame();
  // Bound host work per pass so a continuous or malformed host stream cannot
  // starve the radio TX watchdog and half-duplex turnaround handling.
  uint16_t hostByteBudget = 1024;
  while (Serial.available() > 0 && hostByteBudget-- > 0 &&
         !(usbKissActive && kissPendingFrame)) {
    const uint8_t value = static_cast<uint8_t>(Serial.read());
    if (usbKissActive) {
      processKissByte(value);
      if (!usbKissActive) {
        resetConsoleInputLine();
        break;  // Standard KISS Return: subsequent bytes belong to console.
      }
      continue;
    }
    processConsoleInputByte(value);
  }

  serviceTowerNetwork();
  updateCarrierSense();
  serviceBleKissInput();

  if (txDone) {
    txDone = false;
    finishTxAndRestoreReceiver();
  } else if (txBusy && (millis() - txStartedAt > TX_WATCHDOG_MS)) {
    abortStuckTx();
  }

  // Start one queued host frame only after the validated V5 receiver/TX path
  // is idle. No radio-profile or regulatory decision is made by the KISS parser.
  serviceKissTxQueue();
  serviceStress();
  serviceAutomaticPong();
  serviceDiagnosticPingTimer();
  serviceBleKissNotifications();

  if (linkState != LINK_RX || !receiverRunning) return;

  if (streamDiscontinuous) {
    noInterrupts();
    streamDiscontinuous = false;
    interrupts();
    streamDiscontinuities++;
    resetHdlcDecoder();
  }

  // New bits continue arriving in the ISR while completed frames are delivered.
  while (bitTail != bitHead) {
    const uint8_t bit = bitRing[bitTail];
    bitTail = (bitTail + 1) & BIT_RING_MASK;
    processDecodedHdlcBit(bit);
  }
}