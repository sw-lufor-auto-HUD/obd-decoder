#include "obd_pid.h"

#include <stdio.h>
#include <string.h>

static unsigned int tests_run;
static unsigned int tests_failed;

#define CHECK(condition)                                                       \
  do                                                                           \
  {                                                                            \
    ++tests_run;                                                               \
    if (!(condition))                                                          \
    {                                                                          \
      ++tests_failed;                                                          \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);     \
    }                                                                          \
  } while (0)

static obd_can_frame_t make_frame(
    uint32_t id,
    uint8_t data_0,
    uint8_t data_1,
    uint8_t data_2,
    uint8_t data_3,
    uint8_t data_4)
{
  obd_can_frame_t frame = {0};

  frame.id = id;
  frame.standard_id = 1u;
  frame.data_frame = 1u;
  frame.dlc = 8u;
  frame.data[0] = data_0;
  frame.data[1] = data_1;
  frame.data[2] = data_2;
  frame.data[3] = data_3;
  frame.data[4] = data_4;
  return frame;
}

static obd_can_frame_t make_rpm_response_frame(
    uint32_t id,
    uint32_t rpm_quarters)
{
  return make_frame(
      id,
      0x04u,
      OBD_PID_MODE01_RESPONSE,
      OBD_PID_ENGINE_RPM,
      (uint8_t)(rpm_quarters >> 8u),
      (uint8_t)(rpm_quarters & 0xFFu));
}

static void test_request_encoding(void)
{
  const uint8_t expected[8] = {0x02u, 0x01u, 0x0Cu, 0u, 0u, 0u, 0u, 0u};
  obd_can_frame_t request = {0};

  obd_pid_encode_mode01_request(OBD_PID_ENGINE_RPM, &request);
  CHECK(request.id == OBD_CAN_REQUEST_ID);
  CHECK(request.standard_id == 1u);
  CHECK(request.data_frame == 1u);
  CHECK(request.dlc == 8u);
  CHECK(memcmp(request.data, expected, sizeof(expected)) == 0);
}

static void test_rpm_response_decoding(void)
{
  obd_can_frame_t frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x04u, 0x41u, 0x0Cu, 0x1Fu, 0x41u);
  uint32_t rpm_quarters = 0u;

  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) == OBD_PID_OK);
  CHECK(rpm_quarters == 8001u);

  frame.id = OBD_CAN_RESPONSE_ID_LAST;
  rpm_quarters = 0u;
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) == OBD_PID_OK);
  CHECK(rpm_quarters == 8001u);

  frame.id = OBD_CAN_RESPONSE_ID_FIRST;
  frame.dlc = 5u;
  rpm_quarters = 0u;
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) == OBD_PID_OK);
  CHECK(rpm_quarters == 8001u);
}

static void test_rpm_response_round_trip(void)
{
  obd_can_frame_t frame = make_rpm_response_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 8001u);
  uint32_t decoded_quarters = 0u;

  CHECK(frame.data[0] == 0x04u);
  CHECK(frame.data[1] == 0x41u);
  CHECK(frame.data[2] == 0x0Cu);
  CHECK(frame.data[3] == 0x1Fu);
  CHECK(frame.data[4] == 0x41u);
  CHECK(obd_pid_decode_engine_rpm(&frame, &decoded_quarters) == OBD_PID_OK);
  CHECK(decoded_quarters == 8001u);
}

static void test_text_encoding(void)
{
  char output[32];

  CHECK(obd_pid_encode_engine_rpm_text(8000u, output, sizeof(output)) == 18u);
  CHECK(strcmp(output, "Engine RPM: 2000\r\n") == 0);

  CHECK(obd_pid_encode_engine_rpm_text(8001u, output, sizeof(output)) == 21u);
  CHECK(strcmp(output, "Engine RPM: 2000.25\r\n") == 0);

  CHECK(obd_pid_encode_engine_rpm_text(8002u, output, sizeof(output)) == 21u);
  CHECK(strcmp(output, "Engine RPM: 2000.50\r\n") == 0);

  CHECK(obd_pid_encode_engine_rpm_text(8003u, output, sizeof(output)) == 21u);
  CHECK(strcmp(output, "Engine RPM: 2000.75\r\n") == 0);

  CHECK(obd_pid_encode_engine_rpm_text(0xFFFFu, output, sizeof(output)) == 22u);
  CHECK(strcmp(output, "Engine RPM: 16383.75\r\n") == 0);

  CHECK(obd_pid_encode_engine_rpm_text(8001u, output, 20u) == 0u);
  CHECK(obd_pid_encode_engine_rpm_text(0x10000u, output, sizeof(output)) == 0u);
}

static void test_invalid_responses(void)
{
  obd_can_frame_t frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x04u, 0x41u, 0x0Cu, 0x1Fu, 0x41u);
  uint32_t rpm_quarters = 0u;

  frame.standard_id = 0u;
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_IDENTIFIER);

  frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x04u, 0x41u, 0x0Cu, 0x1Fu, 0x41u);
  frame.data_frame = 0u;
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_FRAME_TYPE);

  frame = make_frame(
      0x7E7u, 0x04u, 0x41u, 0x0Cu, 0x1Fu, 0x41u);
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_ID);

  frame = make_frame(
      0x7F0u, 0x04u, 0x41u, 0x0Cu, 0x1Fu, 0x41u);
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_ID);

  frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x04u, 0x41u, 0x0Cu, 0x1Fu, 0x41u);
  frame.dlc = 4u;
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_DLC);

  frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x14u, 0x41u, 0x0Cu, 0x1Fu, 0x41u);
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_ISO_TP);

  frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x04u, 0x40u, 0x0Cu, 0x1Fu, 0x41u);
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_SERVICE);

  frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x04u, 0x41u, 0x0Du, 0x1Fu, 0x41u);
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_PID);

  frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x03u, 0x41u, 0x0Cu, 0x1Fu, 0x00u);
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_PAYLOAD);

  frame = make_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x05u, 0x41u, 0x0Cu, 0x1Fu, 0x41u);
  frame.data[5] = 0u;
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) ==
        OBD_PID_ERROR_PAYLOAD);
}

static void test_rpm_high_byte_decoding(void)
{
  obd_can_frame_t frame = make_rpm_response_frame(
      OBD_CAN_RESPONSE_ID_FIRST, 0x1234u);
  uint32_t rpm_quarters = 0u;

  CHECK(frame.data[3] == 0x12u);
  CHECK(frame.data[4] == 0x34u);
  CHECK(obd_pid_decode_engine_rpm(&frame, &rpm_quarters) == OBD_PID_OK);
  CHECK(rpm_quarters == 0x1234u);
}

int main(void)
{
  test_request_encoding();
  test_rpm_response_decoding();
  test_rpm_response_round_trip();
  test_text_encoding();
  test_invalid_responses();
  test_rpm_high_byte_decoding();

  if (tests_failed != 0u)
  {
    fprintf(stderr, "%u/%u checks failed\n", tests_failed, tests_run);
    return 1;
  }

  printf("%u checks passed\n", tests_run);
  return 0;
}
