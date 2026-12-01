#include "main.h"
#include "can.h"
#include "usart.h"
#include "gpio.h"
#include "can_ids.h"
#include "obd_pid.h"
#include "obd_scheduler.h"

void SystemClock_Config(void);

volatile uint32_t engine_rpm_quarters = 0;
volatile uint8_t vehicle_speed = 0;
volatile uint8_t throttle_pos = 0;
volatile uint8_t relative_accel_pedal_pos = 0;
volatile uint8_t fuel_pressure = 0;
volatile uint8_t enter_air_temp = 0;
volatile uint8_t coolant_temp = 0;
volatile uint8_t fuel_level = 0;
volatile uint8_t engine_oil_temp = 0;

static obd_scheduler_t obd_scheduler;

static uint8_t OBD_SendMode01Request(uint8_t pid);
static void CAN_ProcessReceivedFrames(void);
static void OBD_RequestScheduler(void);
static void OBD_ServiceResponse(
    const obd_scheduler_response_t *response);
static void OBD_PublishEngineRpm(uint32_t rpm_quarters);

int main(void)
{
  if (HAL_Init() != HAL_OK)
  {
    Error_Handler();
  }

  SystemClock_Config();

  MX_GPIO_Init();
  MX_USART2_UART_Init();
  MX_CAN_Init();
  /* USER CODE BEGIN 2 */
  obd_scheduler_init(&obd_scheduler, HAL_GetTick());
  /* USER CODE END 2 */
  while (1)
  {
    CAN_ProcessReceivedFrames();
    OBD_RequestScheduler();
    HAL_Delay(1u);
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
   */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}

#ifdef USE_FULL_ASSERT
/**
 * @brief  Reports the name of the source file and the source line number
 *         where the assert_param error has occurred.
 * @param  file: pointer to the source file name
 * @param  line: assert_param error line source number
 * @retval None
 */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  (void)file;
  (void)line;
  Error_Handler();
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

static uint8_t OBD_SendMode01Request(uint8_t pid)
{
  return (CAN_Send_Mode01_Request(pid) == HAL_OK) ? 1u : 0u;
}

static void CAN_ProcessReceivedFrames(void)
{
  obd_can_frame_t frame;
  obd_scheduler_response_t response;
  obd_scheduler_response_result_t result;

  while (CAN_Receive_Mode01Frame(&frame) == HAL_OK)
  {
    result = obd_scheduler_accept_frame(
        &obd_scheduler, HAL_GetTick(), &frame, &response);

    if (result == OBD_SCHEDULER_RESPONSE_ENGINE_RPM)
    {
      engine_rpm_quarters = response.rpm_quarters;
      OBD_PublishEngineRpm(response.rpm_quarters);
    }
    else if (result == OBD_SCHEDULER_RESPONSE_PID)
    {
      OBD_ServiceResponse(&response);
    }
  }
}

static void OBD_ServiceResponse(
    const obd_scheduler_response_t *response)
{
  if ((response == NULL) || (response->payload_length < 1u))
  {
    return;
  }

  switch (response->pid)
  {
  case CAN_VEHICLE_SPEED_ID:
    vehicle_speed = response->payload[0];
    break;
  case CAN_THROTTLE_POS_ID:
    throttle_pos = response->payload[0];
    break;
  case CAN_RELATIVE_ACCES_PEDAL_POS_ID:
    relative_accel_pedal_pos = response->payload[0];
    break;
  case CAN_FUEL_PRESSURE_ID:
    fuel_pressure = response->payload[0];
    break;
  case CAN_ENTER_AIR_TEMP_ID:
    enter_air_temp = response->payload[0];
    break;
  case CAN_COOLANT_TEMP_ID:
    coolant_temp = response->payload[0];
    break;
  case CAN_FUEL_LEVEL_ID:
    fuel_level = response->payload[0];
    break;
  case CAN_ENGINE_OIL_TEMP_ID:
    engine_oil_temp = response->payload[0];
    break;
  default:
    break;
  }
}

static void OBD_PublishEngineRpm(uint32_t rpm_quarters)
{
  char message[32];
  size_t message_length;

  message_length = obd_pid_encode_engine_rpm_text(
      rpm_quarters, message, sizeof(message));

  if (message_length != 0u)
  {
    (void)HAL_UART_Transmit(
        &huart2, (uint8_t *)message, (uint16_t)message_length, 100u);
  }
}

static void OBD_RequestScheduler(void)
{
  (void)obd_scheduler_service(
      &obd_scheduler,
      HAL_GetTick(),
      OBD_SendMode01Request,
      NULL);
}
