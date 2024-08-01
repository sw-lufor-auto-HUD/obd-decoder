# 实现功能

## 从OBD接口获取汽车参数
- 引擎转速
- 车辆行驶速度
- 油门位置
- 相对油门位置
- 油压
- 进气温度
- 冷却液温度
- 燃料水平
- 水箱水平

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

# 测试步骤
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

# 编译方法
## 环境准备
1. 安装GNU Arm Embedded Toolchain
   - 下载并安装 `GNU Arm Embedded Toolchain`.
   - 安装后，将安装目录添加到系统环境变`PATH` 中。
2. 安装make工具
   - 下载并安装`GUN Make`
## 编译步骤
### 下载代码
使用以下命令 在`powershell`中导航到项目要放置项目代码的位置
如
```
D:\HUD\
```
随后输入
``` 
git clone https://github.com/sw-lufor-auto-HUD/obd-decoder.git
``` 
项目将被复制到你对应的目录内
### 配置Makefile
以下是一个示例的Makefile内容
```
# Makefile for STM32F103C8T6

# Toolchain binaries
CC=arm-none-eabi-gcc
AS=arm-none-eabi-as
CP=arm-none-eabi-objcopy
SZ=arm-none-eabi-size

# Project name
PROJECT=your_project_name

# Source files
SRC=$(wildcard Core/Src/*.c) $(wildcard Drivers/*.c)

# Include directories
INCLUDES=-ICore/Inc -IDrivers/STM32F1xx_HAL_Driver/Inc -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy -IDrivers/CMSIS/Device/ST/STM32F1xx/Include -IDrivers/CMSIS/Include

# Compiler flags
CFLAGS=$(INCLUDES) -mcpu=cortex-m3 -mthumb -DUSE_HAL_DRIVER -DSTM32F103xB -Og -Wall -fdata-sections -ffunction-sections -g -gdwarf-2

# Linker script
LDSCRIPT=STM32F103C8Tx_FLASH.ld

# Object files
OBJ=$(SRC:.c=.o)

# Rules
all: $(PROJECT).elf

$(PROJECT).elf: $(OBJ)
    $(CC) $(CFLAGS) -T$(LDSCRIPT) -Wl,--gc-sections -o $@ $^ -lc -lm -lnosys
    $(CP) -O ihex $@ $(PROJECT).hex
    $(CP) -O binary $@ $(PROJECT).bin
    $(SZ) $@

%.o: %.c
    $(CC) $(CFLAGS) -c $< -o $@

clean:
    rm -f $(PROJECT).elf $(PROJECT).hex $(PROJECT).bin $(OBJ)
```
### 编译项目
1. 在项目根目录,打开命令行窗口
2. 运行以下命令进行编译
``` 
make
```
这将使用GNU Arm Embedded Toolchain编译项目，并生成二进制文件。
