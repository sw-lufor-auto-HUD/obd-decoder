#include "main.h"
#include "can.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

#include <string.h>
#include <stdio.h>

void SystemClock_Config(void);
#define CAN_COOLANT_TEMP_ID 0x05
#define CAN_FUEL_PRESSURE_ID 0x0A
#define CAN_ENGINE_RPM_ID 0x0C
#define CAN_VEHICLE_SPEED_ID 0x0D
#define CAN_ENTER_AIR_TEMP_ID 0x0F
#define CAN_THROTTLE_POS_ID 0x11
#define CAN_FUEL_LEVEL_ID 0x2F
#define CAN_RELATIVE_ACCES_PEDAL_POS_ID 0x5A
#define CAN_ENGINE_OIL_TEMP_ID 0x5C
/*
high frequency query(7Hz)
ENGINE_RPM
VEHICLE_SPEED
THROTTLE_POS
RELATIVE_ACCES_PEDAL_POS
middle frequency query(1Hz)
FUEL_PRESSURE
ENTER_AIR_TEMP
low frequency query(0.2Hz)
COOLANT_TEMP
FUEL_LEVEL
ENGINE_OIL_TEMP
*/

volatile uint16_t engine_rpm = 0;
volatile uint8_t vehicle_speed = 0;
volatile uint8_t throttle_pos = 0;
volatile uint8_t relative_accel_pedal_pos = 0;
volatile uint8_t fuel_pressure = 0;
volatile uint8_t enter_air_temp = 0;
volatile uint8_t coolant_temp = 0;
volatile uint8_t fuel_level = 0;
volatile uint8_t engine_oil_temp = 0;
volatile uint8_t hm10_configured = 0;

void CAN_Rx_Handler(CAN_RxHeaderTypeDef *rx_header, uint8_t *rx_data);
void CAN_Send_Request(uint8_t pid);
void TIM2_IRQHandler(void);
void HM10_Configure(void);
uint8_t HM10_Check_Configuration(void);

int main(void)
{
  HAL_Init();

  char msg[100];

  SystemClock_Config();

  snprintf(msg, sizeof(msg), "Starting peripheral initialization.\r\n");
  HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);

  MX_GPIO_Init();
  MX_CAN_Init();
  MX_TIM2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  snprintf(msg, sizeof(msg), "Entering main loop.\r\n");
  HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);

  if (!HM10_Check_Configuration())
  {
    HM10_Configure();
  }
  else
  {
    hm10_configured = 1;
  }

  while (!hm10_configured)
  {
    HAL_Delay(1000);
    if (HM10_Check_Configuration())
    {
      hm10_configured = 1;
    }
  }

  HAL_TIM_Base_Start_IT(&htim2); // Start TIM2 with interrupt

  while (1)
  {
    snprintf(msg, sizeof(msg), "Engine RPM: %d\r\n", engine_rpm);
    HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);
    HAL_Delay(1000); // Delay for 1 second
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
  char msg[] = "Error occurred!\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);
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
  char msg[100];
  snprintf(msg, sizeof(msg), "Wrong parameters value: file %s on line %d\r\n", file, line);
  HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
  CAN_RxHeaderTypeDef rx_header;
  uint8_t rx_data[8];

  if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rx_header, rx_data) != HAL_OK)
  {
    Error_Handler();
  }

  CAN_Rx_Handler(&rx_header, rx_data);
}

void CAN_Rx_Handler(CAN_RxHeaderTypeDef *rx_header, uint8_t *rx_data)
{
  if ((rx_header->StdId & 0xFF8) == 0x7E8) // OBD-II response ID range (0x7E8 to 0x7EF)
  {
    switch (rx_data[1])
    {
    case CAN_ENGINE_RPM_ID:
      engine_rpm = ((rx_data[2] << 8) | rx_data[3]) / 4;
      break;
    case CAN_VEHICLE_SPEED_ID:
      vehicle_speed = rx_data[2];
      break;
    case CAN_THROTTLE_POS_ID:
      throttle_pos = rx_data[2];
      break;
    case CAN_RELATIVE_ACCES_PEDAL_POS_ID:
      relative_accel_pedal_pos = rx_data[2];
      break;
    case CAN_FUEL_PRESSURE_ID:
      fuel_pressure = rx_data[2];
      break;
    case CAN_ENTER_AIR_TEMP_ID:
      enter_air_temp = rx_data[2];
      break;
    case CAN_COOLANT_TEMP_ID:
      coolant_temp = rx_data[2];
      break;
    case CAN_FUEL_LEVEL_ID:
      fuel_level = rx_data[2];
      break;
    case CAN_ENGINE_OIL_TEMP_ID:
      engine_oil_temp = rx_data[2];
      break;
    default:
      break;
    }
  }
}

void CAN_Send_Request(uint8_t pid)
{
  CAN_TxHeaderTypeDef tx_header;
  uint8_t tx_data[8] = {0x02, 0x01, pid, 0x00, 0x00, 0x00, 0x00, 0x00};
  uint32_t tx_mailbox;

  tx_header.StdId = 0x7DF; // Standard OBD-II request ID
  tx_header.ExtId = 0x00;
  tx_header.RTR = CAN_RTR_DATA;
  tx_header.IDE = CAN_ID_STD;
  tx_header.DLC = 8;
  tx_header.TransmitGlobalTime = DISABLE;

  if (HAL_CAN_AddTxMessage(&hcan, &tx_header, tx_data, &tx_mailbox) != HAL_OK)
  {
    Error_Handler();
  }
}

void TIM2_IRQHandler(void)
{
  static uint8_t high_freq_counter = 0;
  static uint8_t middle_freq_counter = 0;
  static uint8_t low_freq_counter = 0;

  HAL_TIM_IRQHandler(&htim2);

  high_freq_counter++;
  middle_freq_counter++;
  low_freq_counter++;

  if (high_freq_counter % 1 == 0) // Approximately 7Hz
  {
    switch (high_freq_counter % 4)
    {
    case 0:
      CAN_Send_Request(CAN_ENGINE_RPM_ID);
      break;
    case 1:
      CAN_Send_Request(CAN_VEHICLE_SPEED_ID);
      break;
    case 2:
      CAN_Send_Request(CAN_THROTTLE_POS_ID);
      break;
    case 3:
      CAN_Send_Request(CAN_RELATIVE_ACCES_PEDAL_POS_ID);
      break;
    }
  }

  if (middle_freq_counter >= 7) // Approximately 1Hz
  {
    middle_freq_counter = 0;
    CAN_Send_Request(CAN_FUEL_PRESSURE_ID);
    CAN_Send_Request(CAN_ENTER_AIR_TEMP_ID);
  }

  if (low_freq_counter >= 35) // Approximately 0.2Hz
  {
    low_freq_counter = 0;
    CAN_Send_Request(CAN_COOLANT_TEMP_ID);
    CAN_Send_Request(CAN_FUEL_LEVEL_ID);
    CAN_Send_Request(CAN_ENGINE_OIL_TEMP_ID);
  }
}

void HM10_Configure(void)
{
  char *atCommands[] = {
      "AT\r\n",
      "AT+ROLE0\r\n",
      "AT+NAMEF103_BT\r\n",
      "AT+BAUD4\r\n",
      "AT+RESET\r\n"};

  for (int i = 0; i < 5; i++)
  {
    HAL_UART_Transmit(&huart2, (uint8_t *)atCommands[i], strlen(atCommands[i]), HAL_MAX_DELAY);
    HAL_Delay(1000);
  }

  hm10_configured = 1;
}

uint8_t HM10_Check_Configuration(void)
{
  char response[100];
  char checkCommand[] = "AT+NAME?\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t *)checkCommand, strlen(checkCommand), HAL_MAX_DELAY);
  HAL_UART_Receive(&huart2, (uint8_t *)response, sizeof(response), HAL_MAX_DELAY);

  if (strstr(response, "F103_BT") != NULL)
  {
    return 1;
  }

  return 0;
}