#ifndef OBD_PID_H
#define OBD_PID_H

#include <stddef.h>
#include <stdint.h>

#define OBD_PID_MODE01 0x01u
#define OBD_PID_MODE01_RESPONSE 0x41u
#define OBD_PID_ENGINE_RPM 0x0Cu

#define OBD_CAN_REQUEST_ID 0x7DFu
#define OBD_CAN_RESPONSE_ID_FIRST 0x7E8u
#define OBD_CAN_RESPONSE_ID_LAST 0x7EFu

typedef struct
{
  uint32_t id;
  uint8_t standard_id;
  uint8_t data_frame;
  uint8_t dlc;
  uint8_t data[8];
} obd_can_frame_t;

typedef enum
{
  OBD_PID_OK = 0,
  OBD_PID_ERROR_NULL,
  OBD_PID_ERROR_IDENTIFIER,
  OBD_PID_ERROR_FRAME_TYPE,
  OBD_PID_ERROR_ID,
  OBD_PID_ERROR_DLC,
  OBD_PID_ERROR_ISO_TP,
  OBD_PID_ERROR_SERVICE,
  OBD_PID_ERROR_PID,
  OBD_PID_ERROR_PAYLOAD
} obd_pid_result_t;

typedef struct
{
  uint8_t pid;
  uint8_t payload_length;
  uint8_t payload[6];
} obd_mode01_response_t;

void obd_pid_encode_mode01_request(uint8_t pid, obd_can_frame_t *frame);

obd_pid_result_t obd_pid_decode_mode01_response(
    const obd_can_frame_t *frame,
    obd_mode01_response_t *response);

obd_pid_result_t obd_pid_decode_engine_rpm(
    const obd_can_frame_t *frame,
    uint32_t *rpm_quarters);

size_t obd_pid_encode_engine_rpm_text(
    uint32_t rpm_quarters,
    char *output,
    size_t output_size);

#endif
