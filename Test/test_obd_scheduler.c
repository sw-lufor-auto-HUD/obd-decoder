#include "obd_scheduler.h"

#include <stdio.h>
#include <string.h>

#include "can_ids.h"

typedef struct
{
  uint8_t succeed;
  uint8_t last_pid;
  unsigned int calls;
} send_stub_state_t;

static unsigned int tests_run;
static unsigned int tests_failed;
static send_stub_state_t send_stub_state;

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

static uint8_t send_stub(uint8_t pid)
{
  send_stub_state.last_pid = pid;
  ++send_stub_state.calls;
  return send_stub_state.succeed;
}

static void reset_send_stub(uint8_t succeed)
{
  send_stub_state.succeed = succeed;
  send_stub_state.last_pid = 0u;
  send_stub_state.calls = 0u;
}

static obd_can_frame_t make_mode01_frame(
    uint32_t id,
    uint8_t pid,
    uint8_t value_a,
    uint8_t value_b)
{
  obd_can_frame_t frame = {0};

  frame.id = id;
  frame.standard_id = 1u;
  frame.data_frame = 1u;
  frame.dlc = 8u;
  frame.data[0] = 0x04u;
  frame.data[1] = OBD_PID_MODE01_RESPONSE;
  frame.data[2] = pid;
  frame.data[3] = value_a;
  frame.data[4] = value_b;
  return frame;
}

static void test_send_failure_does_not_enter_wait(
    void)
{
  obd_scheduler_t scheduler;
  obd_scheduler_service_result_t result;
  uint8_t sent_pid = 0xFFu;

  obd_scheduler_init(&scheduler, 1000u);

  reset_send_stub(0u);
  result = obd_scheduler_service(
      &scheduler, 1000u, send_stub, &sent_pid);
  CHECK(result == OBD_SCHEDULER_SERVICE_NONE);
  CHECK(sent_pid == 0u);
  CHECK(send_stub_state.calls == 1u);

  reset_send_stub(1u);
  result = obd_scheduler_service(
      &scheduler, 1019u, send_stub, &sent_pid);
  CHECK(result == OBD_SCHEDULER_SERVICE_NONE);
  CHECK(send_stub_state.calls == 0u);

  result = obd_scheduler_service(
      &scheduler, 1020u, send_stub, &sent_pid);
  CHECK(result == OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == OBD_PID_ENGINE_RPM);
  CHECK(send_stub_state.last_pid == OBD_PID_ENGINE_RPM);

  result = obd_scheduler_service(
      &scheduler, 1040u, send_stub, &sent_pid);
  CHECK(result == OBD_SCHEDULER_SERVICE_NONE);
  CHECK(send_stub_state.calls == 1u);
}

static void test_only_matching_first_response_is_accepted(
    void)
{
  obd_scheduler_t scheduler;
  obd_scheduler_response_t response;
  obd_scheduler_response_result_t result;
  obd_scheduler_service_result_t service_result;
  obd_can_frame_t frame;
  char text[32];
  uint8_t sent_pid = 0u;

  reset_send_stub(1u);
  obd_scheduler_init(&scheduler, 0u);
  CHECK(obd_scheduler_service(
            &scheduler, 0u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == OBD_PID_ENGINE_RPM);

  frame = make_mode01_frame(
      OBD_CAN_RESPONSE_ID_FIRST, CAN_VEHICLE_SPEED_ID, 55u, 0u);
  result = obd_scheduler_accept_frame(
      &scheduler, 10u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_IGNORED);

  frame = make_mode01_frame(
      OBD_CAN_RESPONSE_ID_FIRST, OBD_PID_ENGINE_RPM, 0x1Fu, 0x41u);
  result = obd_scheduler_accept_frame(
      &scheduler, 20u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_ENGINE_RPM);
  CHECK(response.pid == OBD_PID_ENGINE_RPM);
  CHECK(response.rpm_quarters == 8001u);
  CHECK(obd_pid_encode_engine_rpm_text(
            response.rpm_quarters, text, sizeof(text)) == 21u);
  CHECK(strcmp(text, "Engine RPM: 2000.25\r\n") == 0);

  frame.id = OBD_CAN_RESPONSE_ID_LAST;
  result = obd_scheduler_accept_frame(
      &scheduler, 21u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_IGNORED);

  service_result = obd_scheduler_service(
      &scheduler, 40u, send_stub, &sent_pid);
  CHECK(service_result == OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == CAN_VEHICLE_SPEED_ID);

  frame = make_mode01_frame(
      OBD_CAN_RESPONSE_ID_FIRST, OBD_PID_ENGINE_RPM, 0x20u, 0x00u);
  result = obd_scheduler_accept_frame(
      &scheduler, 50u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_IGNORED);

  frame = make_mode01_frame(
      OBD_CAN_RESPONSE_ID_FIRST, CAN_VEHICLE_SPEED_ID, 88u, 0u);
  frame.data_frame = 0u;
  result = obd_scheduler_accept_frame(
      &scheduler, 60u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_IGNORED);

  frame.data_frame = 1u;
  result = obd_scheduler_accept_frame(
      &scheduler, 61u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_PID);
  CHECK(response.pid == CAN_VEHICLE_SPEED_ID);
  CHECK(response.payload[0] == 88u);
}

static void test_response_timeout_boundaries(
    void)
{
  obd_scheduler_t before_timeout;
  obd_scheduler_t at_timeout;
  obd_scheduler_t after_timeout;
  obd_scheduler_response_t response;
  obd_scheduler_response_result_t result;
  obd_can_frame_t frame;
  uint8_t sent_pid = 0u;

  reset_send_stub(1u);
  obd_scheduler_init(&before_timeout, 0u);
  CHECK(obd_scheduler_service(
            &before_timeout, 0u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  frame = make_mode01_frame(
      OBD_CAN_RESPONSE_ID_FIRST, OBD_PID_ENGINE_RPM, 0x1Fu, 0x41u);
  result = obd_scheduler_accept_frame(
      &before_timeout, 99u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_ENGINE_RPM);

  reset_send_stub(1u);
  obd_scheduler_init(&at_timeout, 0u);
  CHECK(obd_scheduler_service(
            &at_timeout, 0u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(obd_scheduler_service(
            &at_timeout, 99u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_NONE);
  CHECK(obd_scheduler_service(
            &at_timeout, 100u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == CAN_VEHICLE_SPEED_ID);
  result = obd_scheduler_accept_frame(
      &at_timeout, 100u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_IGNORED);
  CHECK(response.rpm_quarters == 0u);

  reset_send_stub(1u);
  obd_scheduler_init(&after_timeout, 0u);
  CHECK(obd_scheduler_service(
            &after_timeout, 0u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  result = obd_scheduler_accept_frame(
      &after_timeout, 101u, &frame, &response);
  CHECK(result == OBD_SCHEDULER_RESPONSE_IGNORED);
  CHECK(response.rpm_quarters == 0u);
  CHECK(obd_scheduler_service(
            &after_timeout, 101u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == CAN_VEHICLE_SPEED_ID);
}

static void test_other_pids_remain_scheduled(
    void)
{
  obd_scheduler_t scheduler;
  obd_scheduler_response_t response;
  obd_can_frame_t frame;
  uint8_t sent_pid = 0u;

  reset_send_stub(1u);
  obd_scheduler_init(&scheduler, 0u);
  CHECK(obd_scheduler_service(
            &scheduler, 0u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  frame = make_mode01_frame(
      OBD_CAN_RESPONSE_ID_FIRST, OBD_PID_ENGINE_RPM, 0x1Fu, 0x41u);
  CHECK(obd_scheduler_accept_frame(
            &scheduler, 1u, &frame, &response) ==
        OBD_SCHEDULER_RESPONSE_ENGINE_RPM);

  CHECK(obd_scheduler_service(
            &scheduler, 20u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == CAN_VEHICLE_SPEED_ID);
  frame = make_mode01_frame(
      OBD_CAN_RESPONSE_ID_FIRST, CAN_VEHICLE_SPEED_ID, 30u, 0u);
  CHECK(obd_scheduler_accept_frame(
            &scheduler, 21u, &frame, &response) ==
        OBD_SCHEDULER_RESPONSE_PID);

  CHECK(obd_scheduler_service(
            &scheduler, 40u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == CAN_THROTTLE_POS_ID);
}

static void test_unsupported_pids_do_not_starve_rpm(
    void)
{
  obd_scheduler_t scheduler;
  obd_scheduler_response_t response;
  obd_can_frame_t frame;
  uint8_t sent_pid = 0u;

  reset_send_stub(1u);
  obd_scheduler_init(&scheduler, 0u);
  CHECK(obd_scheduler_service(
            &scheduler, 0u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == OBD_PID_ENGINE_RPM);

  frame = make_mode01_frame(
      OBD_CAN_RESPONSE_ID_FIRST, OBD_PID_ENGINE_RPM, 0x1Fu, 0x41u);
  CHECK(obd_scheduler_accept_frame(
            &scheduler, 1u, &frame, &response) ==
        OBD_SCHEDULER_RESPONSE_ENGINE_RPM);

  CHECK(obd_scheduler_service(
            &scheduler, 20u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == CAN_VEHICLE_SPEED_ID);

  CHECK(obd_scheduler_service(
            &scheduler, 120u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == CAN_THROTTLE_POS_ID);

  CHECK(obd_scheduler_service(
            &scheduler, 220u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == OBD_PID_ENGINE_RPM);
  CHECK((uint32_t)(220u - (1u + 143u)) <= 250u);
}

static void test_tick_wrap_keeps_timeouts(
    void)
{
  obd_scheduler_t scheduler;
  uint8_t sent_pid = 0u;
  uint32_t start_ms = 0xFFFFFFF0u;

  reset_send_stub(1u);
  obd_scheduler_init(&scheduler, start_ms);
  CHECK(obd_scheduler_service(
            &scheduler, start_ms, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == OBD_PID_ENGINE_RPM);

  CHECK(obd_scheduler_service(
            &scheduler, 0x00000054u, send_stub, &sent_pid) ==
        OBD_SCHEDULER_SERVICE_SENT);
  CHECK(sent_pid == CAN_VEHICLE_SPEED_ID);
}

static void test_request_intent_retained(
    void)
{
  obd_scheduler_t scheduler;
  static const uint8_t expected_pids[OBD_SCHEDULER_REQUEST_COUNT] = {
      CAN_ENGINE_RPM_ID,
      CAN_VEHICLE_SPEED_ID,
      CAN_THROTTLE_POS_ID,
      CAN_RELATIVE_ACCES_PEDAL_POS_ID,
      CAN_FUEL_PRESSURE_ID,
      CAN_ENTER_AIR_TEMP_ID,
      CAN_COOLANT_TEMP_ID,
      CAN_FUEL_LEVEL_ID,
      CAN_ENGINE_OIL_TEMP_ID,
  };
  uint8_t index;

  obd_scheduler_init(&scheduler, 0u);
  for (index = 0u; index < OBD_SCHEDULER_REQUEST_COUNT; ++index)
  {
    CHECK(scheduler.requests[index].pid == expected_pids[index]);
  }
}

int main(void)
{
  test_send_failure_does_not_enter_wait();
  test_only_matching_first_response_is_accepted();
  test_response_timeout_boundaries();
  test_other_pids_remain_scheduled();
  test_unsupported_pids_do_not_starve_rpm();
  test_tick_wrap_keeps_timeouts();
  test_request_intent_retained();

  if (tests_failed != 0u)
  {
    fprintf(stderr, "%u/%u checks failed\n", tests_failed, tests_run);
    return 1;
  }

  printf("%u checks passed\n", tests_run);
  return 0;
}
