import asyncio
from bleak import BleakScanner, BleakClient
from bleak.exc import BleakError

# 蓝牙设备地址
TARGET_ADDRESS = "CBBB02DA-7D00-0B54-B779-0E73CFF832F9"

# 扫描蓝牙设备
async def scan_bluetooth_devices():
    print("Scanning for devices...")
    devices = await BleakScanner.discover()
    if devices:
        print("Devices found:")
        for device in devices:
            print(f"Device: {device.name}, Address: {device.address}")
            if device.address == TARGET_ADDRESS:
                await connect_and_show_info(device.address)
    else:
        print("No devices found.")
    return devices

# 连接到指定地址的蓝牙设备并显示所有信息
async def connect_and_show_info(address):
    print(f"Attempting to connect to {address}...")
    try:
        async with BleakClient(address) as client:
            print(f"Connected to {address}")

            # 获取设备的所有服务和特征
            services = await client.get_services()
            for service in services:
                print(f"Service: {service.uuid} - {service.description}")
                for characteristic in service.characteristics:
                    print(f"  Characteristic: {characteristic.uuid} - {characteristic.description}")
                    # 打印特征的属性
                    print(f"    Properties: {characteristic.properties}")
                    # 如果特征支持读取操作，则读取并显示它的值
                    if "read" in characteristic.properties:
                        try:
                            value = await client.read_gatt_char(characteristic.uuid)
                            print(f"    Value: {value}")
                        except Exception as e:
                            print(f"    Failed to read characteristic {characteristic.uuid}: {e}")
                    # 如果特征支持通知操作，则开始通知并显示数据
                    if "notify" in characteristic.properties:
                        def handle_data(sender, data):
                            print(f"    Received notification from {sender}: {data}")
                        await client.start_notify(characteristic.uuid, handle_data)
                        print(f"    Notification started for characteristic {characteristic.uuid}")

            # 等待一定时间以接收可能的通知
            await asyncio.sleep(10)  # 可以根据需要调整等待时间
            # 停止所有通知
            for service in services:
                for characteristic in service.characteristics:
                    if "notify" in characteristic.properties:
                        await client.stop_notify(characteristic.uuid)
                        print(f"Notification stopped for characteristic {characteristic.uuid}")

    except BleakError as e:
        print(f"Failed to connect: {e}")

if __name__ == "__main__":
    print("Starting Bluetooth device scan...")
    devices = asyncio.run(scan_bluetooth_devices())
    if not devices:
        print("No devices found.")
