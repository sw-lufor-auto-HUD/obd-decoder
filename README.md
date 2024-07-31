# 硬件说明

## 使用的元件
- **STM32F103C8T6** - 主控制器
- **MCP2551** - CAN总线驱动
- **HM-10** - 蓝牙模块

## 引脚设置

### STM32F103C8T6
- **PA2, PA3** - USART2 (接 HM-10)
- **PA11, PA12** - CAN_RX (接 MCP2551 RXD), CAN_TX (接 MCP2551 TXD)
- **PA13, PA14** - SWDIO, SWCLK (预留，用于调试)

### MCP2551
- **RXD** - 接 STM32F103C8T6 的 PA11
- **TXD** - 接 STM32F103C8T6 的 PA12
- **VCC** - 接 5V 电源
- **GND** - 接 地线
- **CANH, CANL** - 接 OBD 接口的 CAN 总线

### HM-10
- **VCC** - 接 3.3V 电源
- **GND** - 接 地线
- **TXD** - 接 STM32F103C8T6 的 PA3 (USART2_RX)
- **RXD** - 接 STM32F103C8T6 的 PA2 (USART2_TX)

## 其他连接
- **供电电压** - 5V (来自 OBD 接口 需处理)
- **OBD 接口** - 提供 12V 供电，地线接 OBD 接口的地线

