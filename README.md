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

## 测试步骤

您可以通过运行测试脚本来获取 MCU 的输出数据。

### 环境准备

首先，确保您的计算机上安装了 Python 环境。

然后，安装 `pybluez` 包：

```bash
pip install pybluez
```
### 获取蓝牙地址
运行以下命令获取 HM-10 模块的蓝牙地址：
```
python TEST/get-bt-address.py
```
如果 MCU 正常工作，您将看到类似如下的控制台输出：
```
Device: F103_BT,Address:xx:xx:xx:xx:xx:xx
```
将上述输出的地址复制，并替换到脚本中的 bd_addr 变量中。
### 获取MCU输出
``` 
python TEST/get-output.py
```
如果一切工作正常,您将在终端中看到来自MCU的输出