#define HOST_TEST
#include "../Packet_1200/Packet_1200.ino"

#include <assert.h>
#include <stdio.h>

void hal_host_write(uint8_t) {}

static void resetQueue(void) {
  txq_head = 0;
  txq_tail = 0;
  txq_count = 0;
  tx_active = false;
  ptt_on = false;
}

static void resetParser(KissHostParser &parser) {
  parser.len = 0;
  parser.escaped = false;
  parser.in_frame = false;
  parser.discard_frame = false;
  parser.pending_len = 0;
  parser.pending = false;
}

static void resetParsers(void) {
  resetParser(usb_kiss_parser);
  resetParser(classic_kiss_parser);
  resetParser(ble_kiss_parser);
}

static void sendKiss(uint8_t host, const uint8_t *frame, size_t length) {
  kiss_host_byte(host, KISS_FEND);
  kiss_host_byte(host, 0x00);
  for (size_t i = 0; i < length; i++) {
    if (frame[i] == KISS_FEND) {
      kiss_host_byte(host, KISS_FESC);
      kiss_host_byte(host, KISS_TFEND);
    } else if (frame[i] == KISS_FESC) {
      kiss_host_byte(host, KISS_FESC);
      kiss_host_byte(host, KISS_TFESC);
    } else {
      kiss_host_byte(host, frame[i]);
    }
  }
  kiss_host_byte(host, KISS_FEND);
}

static void testEscapingAndIndependentStreams(void) {
  resetQueue();
  resetParsers();
  const uint8_t a[] = {0x01, KISS_FEND, KISS_FESC, 0x7E};
  const uint8_t b[] = {0x22, 0x33};

  kiss_host_byte(KISS_HOST_USB, KISS_FEND);
  kiss_host_byte(KISS_HOST_USB, 0x00);
  kiss_host_byte(KISS_HOST_USB, a[0]);
  sendKiss(KISS_HOST_CLASSIC, b, sizeof(b));
  for (size_t i = 1; i < sizeof(a); i++) {
    if (a[i] == KISS_FEND) {
      kiss_host_byte(KISS_HOST_USB, KISS_FESC);
      kiss_host_byte(KISS_HOST_USB, KISS_TFEND);
    } else if (a[i] == KISS_FESC) {
      kiss_host_byte(KISS_HOST_USB, KISS_FESC);
      kiss_host_byte(KISS_HOST_USB, KISS_TFESC);
    } else {
      kiss_host_byte(KISS_HOST_USB, a[i]);
    }
  }
  kiss_host_byte(KISS_HOST_USB, KISS_FEND);

  assert(txq_count == 2);
  assert(txq_len[0] == sizeof(b));
  assert(memcmp(txq_buf[0], b, sizeof(b)) == 0);
  assert(txq_len[1] == sizeof(a));
  assert(memcmp(txq_buf[1], a, sizeof(a)) == 0);
}

static void testQueueBackpressureRetainsFrame(void) {
  resetQueue();
  resetParsers();
  for (uint8_t i = 0; i < TXQ_LEN; i++) {
    assert(tnc_tx_enqueue(&i, 1));
  }
  const uint8_t frame[] = {0x12, 0x34};

  sendKiss(KISS_HOST_USB, frame, sizeof(frame));
  assert(txq_count == TXQ_LEN);
  assert(usb_kiss_parser.pending);
  assert(usb_kiss_parser.pending_len == sizeof(frame));
  assert(memcmp(usb_kiss_parser.pending_frame, frame, sizeof(frame)) == 0);

  assert(tnc_tx_begin());
  kiss_service_pending(KISS_HOST_USB);
  assert(!usb_kiss_parser.pending);
  assert(txq_count == TXQ_LEN);
  tnc_tx_abort();
}

static void testPendingHostsAreServicedFairly(void) {
  resetQueue();
  resetParsers();
  for (uint8_t i = 0; i < TXQ_LEN - 2; i++) {
    assert(tnc_tx_enqueue(&i, 1));
  }
  KissHostParser *parsers[] = {
    &usb_kiss_parser, &classic_kiss_parser, &ble_kiss_parser
  };
  for (uint8_t i = 0; i < 3; i++) {
    parsers[i]->pending_frame[0] = static_cast<uint8_t>(0xA0 + i);
    parsers[i]->pending_len = 1;
    parsers[i]->pending = true;
  }
  pending_service_next = 0;

  kiss_service_pending_hosts();
  assert(txq_count == TXQ_LEN);
  assert(!usb_kiss_parser.pending);
  assert(!classic_kiss_parser.pending);
  assert(ble_kiss_parser.pending);

  assert(tnc_tx_begin());
  kiss_service_pending_hosts();
  assert(txq_count == TXQ_LEN);
  assert(!ble_kiss_parser.pending);
  tnc_tx_abort();
}

static void testMalformedAndOversizeFramesAreDiscarded(void) {
  resetQueue();
  resetParsers();
  const uint32_t dropsBefore = stat_kiss_input_drops;

  kiss_host_byte(KISS_HOST_USB, KISS_FEND);
  kiss_host_byte(KISS_HOST_USB, 0x00);
  for (uint16_t i = 0; i < MAX_FRAME + 1; i++) kiss_host_byte(KISS_HOST_USB, 0x55);
  kiss_host_byte(KISS_HOST_USB, KISS_FEND);
  assert(txq_count == 0);

  const uint8_t validFrame[] = {0x41};
  sendKiss(KISS_HOST_USB, validFrame, sizeof(validFrame));
  assert(txq_count == 1);
  resetQueue();

  kiss_host_byte(KISS_HOST_USB, KISS_FEND);
  kiss_host_byte(KISS_HOST_USB, 0x00);
  kiss_host_byte(KISS_HOST_USB, KISS_FESC);
  kiss_host_byte(KISS_HOST_USB, 0x00);
  kiss_host_byte(KISS_HOST_USB, 0x41);
  kiss_host_byte(KISS_HOST_USB, KISS_FEND);
  assert(txq_count == 0);
  assert(stat_kiss_input_drops >= dropsBefore + 2);
}

int main(void) {
  testEscapingAndIndependentStreams();
  testQueueBackpressureRetainsFrame();
  testPendingHostsAreServicedFairly();
  testMalformedAndOversizeFramesAreDiscarded();
  puts("Packet_1200 KISS host tests passed");
  return 0;
}
