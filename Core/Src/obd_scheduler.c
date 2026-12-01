#include "obd_scheduler.h"

#include "can_ids.h"

typedef struct
{
  uint8_t pid;
  uint16_t period_ms;
  uint16_t start_delay_ms;
} obd_scheduler_request_config_t;

static const obd_scheduler_request_config_t request_configs[
    OBD_SCHEDULER_REQUEST_COUNT] = {
    {CAN_ENGINE_RPM_ID, 143u, 0u},
    {CAN_VEHICLE_SPEED_ID, 143u, 20u},
    {CAN_THROTTLE_POS_ID, 143u, 40u},
    {CAN_RELATIVE_ACCES_PEDAL_POS_ID, 143u, 60u},
    {CAN_FUEL_PRESSURE_ID, 1000u, 80u},
    {CAN_ENTER_AIR_TEMP_ID, 1000u, 100u},
    {CAN_COOLANT_TEMP_ID, 5000u, 120u},
    {CAN_FUEL_LEVEL_ID, 5000u, 140u},
    {CAN_ENGINE_OIL_TEMP_ID, 5000u, 160u},
};

static uint8_t OBD_Scheduler_TimeReached(uint32_t now_ms, uint32_t due_ms)
{
  return (((now_ms - due_ms) & 0x80000000u) == 0u) ? 1u : 0u;
}

static uint16_t OBD_Scheduler_TimeoutBackoff(
    const obd_scheduler_request_t *request)
{
  return (request->period_ms > OBD_SCHEDULER_TIMEOUT_BACKOFF_MS) ?
      request->period_ms : OBD_SCHEDULER_TIMEOUT_BACKOFF_MS;
}

static void OBD_Scheduler_ExpireRequestIfNeeded(
    obd_scheduler_t *scheduler,
    uint32_t now_ms)
{
  obd_scheduler_request_t *request;
  uint32_t elapsed_ms;

  if (scheduler->request_in_flight == 0u)
  {
    return;
  }

  elapsed_ms = now_ms - scheduler->in_flight_sent_ms;
  if (elapsed_ms < OBD_SCHEDULER_RESPONSE_TIMEOUT_MS)
  {
    return;
  }

  request = &scheduler->requests[scheduler->in_flight_request];
  request->next_due_ms = now_ms + OBD_Scheduler_TimeoutBackoff(request);
  scheduler->request_in_flight = 0u;
}

static uint8_t OBD_Scheduler_SelectDueRequest(
    const obd_scheduler_t *scheduler,
    uint32_t now_ms)
{
  uint8_t checked;

  if (OBD_Scheduler_TimeReached(
          now_ms, scheduler->requests[0u].next_due_ms) != 0u)
  {
    return 0u;
  }

  for (checked = 0u; checked < OBD_SCHEDULER_REQUEST_COUNT; ++checked)
  {
    uint8_t request_index =
        (uint8_t)((scheduler->next_request + checked) %
                  OBD_SCHEDULER_REQUEST_COUNT);

    if ((request_index != 0u) &&
        (OBD_Scheduler_TimeReached(
             now_ms, scheduler->requests[request_index].next_due_ms) != 0u))
    {
      return request_index;
    }
  }

  return OBD_SCHEDULER_REQUEST_COUNT;
}

static void OBD_Scheduler_CompleteRequest(
    obd_scheduler_t *scheduler,
    uint32_t now_ms,
    uint8_t request_index)
{
  scheduler->requests[request_index].next_due_ms =
      now_ms + scheduler->requests[request_index].period_ms;
  scheduler->request_in_flight = 0u;
}

void obd_scheduler_init(obd_scheduler_t *scheduler, uint32_t now_ms)
{
  uint8_t index;

  if (scheduler == NULL)
  {
    return;
  }

  for (index = 0u; index < OBD_SCHEDULER_REQUEST_COUNT; ++index)
  {
    scheduler->requests[index].pid = request_configs[index].pid;
    scheduler->requests[index].period_ms = request_configs[index].period_ms;
    scheduler->requests[index].next_due_ms =
        now_ms + request_configs[index].start_delay_ms;
  }

  scheduler->last_request_attempt_ms =
      now_ms - OBD_SCHEDULER_MIN_REQUEST_SPACING_MS;
  scheduler->in_flight_sent_ms = now_ms;
  scheduler->next_request = 1u;
  scheduler->initialized = 1u;
  scheduler->request_in_flight = 0u;
  scheduler->in_flight_request = 0u;
}

obd_scheduler_service_result_t obd_scheduler_service(
    obd_scheduler_t *scheduler,
    uint32_t now_ms,
    obd_scheduler_send_fn_t send,
    uint8_t *sent_pid)
{
  obd_scheduler_request_t *request;
  uint8_t request_index;

  if (sent_pid != NULL)
  {
    *sent_pid = 0u;
  }

  if ((scheduler == NULL) || (send == NULL))
  {
    return OBD_SCHEDULER_SERVICE_NONE;
  }

  if (scheduler->initialized == 0u)
  {
    obd_scheduler_init(scheduler, now_ms);
  }

  OBD_Scheduler_ExpireRequestIfNeeded(scheduler, now_ms);
  if (scheduler->request_in_flight != 0u)
  {
    return OBD_SCHEDULER_SERVICE_NONE;
  }

  if ((uint32_t)(now_ms - scheduler->last_request_attempt_ms) <
      OBD_SCHEDULER_MIN_REQUEST_SPACING_MS)
  {
    return OBD_SCHEDULER_SERVICE_NONE;
  }

  request_index = OBD_Scheduler_SelectDueRequest(scheduler, now_ms);
  if (request_index >= OBD_SCHEDULER_REQUEST_COUNT)
  {
    return OBD_SCHEDULER_SERVICE_NONE;
  }

  request = &scheduler->requests[request_index];
  scheduler->last_request_attempt_ms = now_ms;
  if (send(request->pid) == 0u)
  {
    return OBD_SCHEDULER_SERVICE_NONE;
  }

  scheduler->request_in_flight = 1u;
  scheduler->in_flight_request = request_index;
  scheduler->in_flight_sent_ms = now_ms;
  scheduler->next_request =
      (uint8_t)((request_index + 1u) % OBD_SCHEDULER_REQUEST_COUNT);
  request->next_due_ms = now_ms + request->period_ms;

  if (sent_pid != NULL)
  {
    *sent_pid = request->pid;
  }

  return OBD_SCHEDULER_SERVICE_SENT;
}

obd_scheduler_response_result_t obd_scheduler_accept_frame(
    obd_scheduler_t *scheduler,
    uint32_t now_ms,
    const obd_can_frame_t *frame,
    obd_scheduler_response_t *response)
{
  obd_mode01_response_t decoded;
  obd_scheduler_request_t *request;
  uint8_t index;

  if (response != NULL)
  {
    response->pid = 0u;
    response->payload_length = 0u;
    response->rpm_quarters = 0u;
  }

  if ((scheduler == NULL) || (scheduler->initialized == 0u) ||
      (frame == NULL))
  {
    return OBD_SCHEDULER_RESPONSE_IGNORED;
  }

  OBD_Scheduler_ExpireRequestIfNeeded(scheduler, now_ms);
  if (scheduler->request_in_flight == 0u)
  {
    return OBD_SCHEDULER_RESPONSE_IGNORED;
  }

  if (obd_pid_decode_mode01_response(frame, &decoded) != OBD_PID_OK)
  {
    return OBD_SCHEDULER_RESPONSE_IGNORED;
  }

  index = scheduler->in_flight_request;
  request = &scheduler->requests[index];
  if (decoded.pid != request->pid)
  {
    return OBD_SCHEDULER_RESPONSE_IGNORED;
  }

  if (response != NULL)
  {
    response->pid = decoded.pid;
    response->payload_length = decoded.payload_length;
    for (uint8_t payload_index = 0u;
         payload_index < decoded.payload_length;
         ++payload_index)
    {
      response->payload[payload_index] = decoded.payload[payload_index];
    }
  }

  if (request->pid == OBD_PID_ENGINE_RPM)
  {
    uint32_t rpm_quarters;

    if (obd_pid_decode_engine_rpm(frame, &rpm_quarters) != OBD_PID_OK)
    {
      return OBD_SCHEDULER_RESPONSE_IGNORED;
    }

    if (response != NULL)
    {
      response->rpm_quarters = rpm_quarters;
    }
    OBD_Scheduler_CompleteRequest(scheduler, now_ms, index);
    return OBD_SCHEDULER_RESPONSE_ENGINE_RPM;
  }

  if (decoded.payload_length < 1u)
  {
    return OBD_SCHEDULER_RESPONSE_IGNORED;
  }

  OBD_Scheduler_CompleteRequest(scheduler, now_ms, index);
  return OBD_SCHEDULER_RESPONSE_PID;
}
