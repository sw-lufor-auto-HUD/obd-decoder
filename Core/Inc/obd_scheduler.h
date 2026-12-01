#ifndef OBD_SCHEDULER_H
#define OBD_SCHEDULER_H

#include "obd_pid.h"

#define OBD_SCHEDULER_REQUEST_COUNT 9u
#define OBD_SCHEDULER_RESPONSE_TIMEOUT_MS 100u
#define OBD_SCHEDULER_TIMEOUT_BACKOFF_MS 500u
#define OBD_SCHEDULER_MIN_REQUEST_SPACING_MS 20u

typedef uint8_t (*obd_scheduler_send_fn_t)(uint8_t pid);

typedef enum
{
  OBD_SCHEDULER_SERVICE_NONE = 0,
  OBD_SCHEDULER_SERVICE_SENT
} obd_scheduler_service_result_t;

typedef enum
{
  OBD_SCHEDULER_RESPONSE_IGNORED = 0,
  OBD_SCHEDULER_RESPONSE_ENGINE_RPM,
  OBD_SCHEDULER_RESPONSE_PID
} obd_scheduler_response_result_t;

typedef struct
{
  uint8_t pid;
  uint8_t payload_length;
  uint8_t payload[6];
  uint32_t rpm_quarters;
} obd_scheduler_response_t;

typedef struct
{
  uint8_t pid;
  uint16_t period_ms;
  uint32_t next_due_ms;
} obd_scheduler_request_t;

typedef struct
{
  obd_scheduler_request_t requests[OBD_SCHEDULER_REQUEST_COUNT];
  uint32_t last_request_attempt_ms;
  uint32_t in_flight_sent_ms;
  uint8_t next_request;
  uint8_t initialized;
  uint8_t request_in_flight;
  uint8_t in_flight_request;
} obd_scheduler_t;

void obd_scheduler_init(obd_scheduler_t *scheduler, uint32_t now_ms);

obd_scheduler_service_result_t obd_scheduler_service(
    obd_scheduler_t *scheduler,
    uint32_t now_ms,
    obd_scheduler_send_fn_t send,
    uint8_t *sent_pid);

obd_scheduler_response_result_t obd_scheduler_accept_frame(
    obd_scheduler_t *scheduler,
    uint32_t now_ms,
    const obd_can_frame_t *frame,
    obd_scheduler_response_t *response);

#endif
