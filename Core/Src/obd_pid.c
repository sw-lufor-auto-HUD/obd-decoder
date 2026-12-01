#include "obd_pid.h"

#include <stdio.h>

#define OBD_ISO_TP_SINGLE_FRAME 0x00u
#define OBD_MODE01_RESPONSE_MIN_PAYLOAD 2u
#define OBD_MODE01_RESPONSE_MAX_PAYLOAD 6u

obd_pid_result_t obd_pid_decode_mode01_response(
    const obd_can_frame_t *frame,
    obd_mode01_response_t *response)
{
  uint8_t single_frame_length;
  uint8_t index;

  if ((frame == NULL) || (response == NULL))
  {
    return OBD_PID_ERROR_NULL;
  }

  if (frame->standard_id == 0u)
  {
    return OBD_PID_ERROR_IDENTIFIER;
  }

  if (frame->data_frame == 0u)
  {
    return OBD_PID_ERROR_FRAME_TYPE;
  }

  if ((frame->id < OBD_CAN_RESPONSE_ID_FIRST) ||
      (frame->id > OBD_CAN_RESPONSE_ID_LAST))
  {
    return OBD_PID_ERROR_ID;
  }

  if ((frame->dlc < 3u) || (frame->dlc > 8u))
  {
    return OBD_PID_ERROR_DLC;
  }

  if ((frame->data[0] & 0xF0u) != OBD_ISO_TP_SINGLE_FRAME)
  {
    return OBD_PID_ERROR_ISO_TP;
  }

  single_frame_length = frame->data[0] & 0x0Fu;
  if ((single_frame_length < OBD_MODE01_RESPONSE_MIN_PAYLOAD) ||
      (single_frame_length > OBD_MODE01_RESPONSE_MAX_PAYLOAD) ||
      (frame->dlc < (uint8_t)(single_frame_length + 1u)))
  {
    return OBD_PID_ERROR_DLC;
  }

  if (frame->data[1] != OBD_PID_MODE01_RESPONSE)
  {
    return OBD_PID_ERROR_SERVICE;
  }

  response->pid = frame->data[2];
  response->payload_length = (uint8_t)(single_frame_length - 2u);
  for (index = 0u; index < response->payload_length; ++index)
  {
    response->payload[index] = frame->data[3u + index];
  }

  return OBD_PID_OK;
}

void obd_pid_encode_mode01_request(uint8_t pid, obd_can_frame_t *frame)
{
  uint8_t index;

  if (frame == NULL)
  {
    return;
  }

  frame->id = OBD_CAN_REQUEST_ID;
  frame->standard_id = 1u;
  frame->data_frame = 1u;
  frame->dlc = 8u;
  frame->data[0] = 0x02u;
  frame->data[1] = OBD_PID_MODE01;
  frame->data[2] = pid;
  for (index = 3u; index < 8u; ++index)
  {
    frame->data[index] = 0u;
  }
}

obd_pid_result_t obd_pid_decode_engine_rpm(
    const obd_can_frame_t *frame,
    uint32_t *rpm_quarters)
{
  obd_mode01_response_t response;
  obd_pid_result_t result;
  uint16_t raw_rpm;

  if (rpm_quarters == NULL)
  {
    return OBD_PID_ERROR_NULL;
  }

  result = obd_pid_decode_mode01_response(frame, &response);
  if (result != OBD_PID_OK)
  {
    return result;
  }

  if (response.pid != OBD_PID_ENGINE_RPM)
  {
    return OBD_PID_ERROR_PID;
  }

  if (response.payload_length != 2u)
  {
    return OBD_PID_ERROR_PAYLOAD;
  }

  raw_rpm = (uint16_t)(((uint16_t)response.payload[0] << 8u) |
                       response.payload[1]);
  *rpm_quarters = raw_rpm;
  return OBD_PID_OK;
}

size_t obd_pid_encode_engine_rpm_text(
    uint32_t rpm_quarters,
    char *output,
    size_t output_size)
{
  uint32_t whole_rpm;
  uint32_t fraction;
  int written;

  if ((output == NULL) || (output_size == 0u) || (rpm_quarters > 0xFFFFu))
  {
    return 0u;
  }

  whole_rpm = rpm_quarters / 4u;
  fraction = rpm_quarters & 0x03u;
  if (fraction == 0u)
  {
    written = snprintf(output, output_size, "Engine RPM: %lu\r\n",
                       (unsigned long)whole_rpm);
  }
  else
  {
    written = snprintf(output, output_size, "Engine RPM: %lu.%02lu\r\n",
                       (unsigned long)whole_rpm,
                       (unsigned long)(fraction * 25u));
  }

  if ((written < 0) || ((size_t)written >= output_size))
  {
    output[0] = '\0';
    return 0u;
  }

  return (size_t)written;
}
