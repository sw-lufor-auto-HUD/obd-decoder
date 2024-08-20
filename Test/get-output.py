import asyncio
from bleak import BleakScanner, BleakClient
from bleak.exc import BleakError

# 扫描蓝牙设备
async def scan_bluetooth_devices():
    print("Scanning for devices...")
    devices = await BleakScanner.discover()
    if devices:
        print("Devices found:")
        for device in devices:
            print(f"Device: {device.name}, Address: {device.address}")
    else:
        print("No devices found.")
    return devices

# 连接到HM-10设备并读取数据
async def connect_and_read(address):
    print(f"Attempting to connect to {address}...")
    try:
        async with BleakClient(address) as client:
            print(f"Connected to {address}")

            # HM-10的服务和特征UUID
            characteristic_uuid = "0000ffe1-0000-1000-8000-00805f9b34fb"

            # 注册一个回调函数来处理接收到的数据
            def handle_data(sender, data):
                print(f"Received data: {data.decode('utf-8')}")  # 假设数据是字符串

            print(f"Starting notification for characteristic {characteristic_uuid}...")
            await client.start_notify(characteristic_uuid, handle_data)
            print("Notification started.")

            # 持续接收数据，保持连接
            try:
                while True:
                    await asyncio.sleep(1)
                    print("Waiting for data...")
            except KeyboardInterrupt:
                print("Disconnected by user")

            print(f"Stopping notification for characteristic {characteristic_uuid}...")
            await client.stop_notify(characteristic_uuid)
            print("Notification stopped.")

    except BleakError as e:
        print(f"Failed to connect: {e}")

if __name__ == "__main__":
    print("Starting Bluetooth device scan...")
    devices = asyncio.run(scan_bluetooth_devices())
    for device in devices:
        if device.name and "F103_BT" in device.name:
            address = device.address
            print(f"HM-10 device found with address: {address}")
            asyncio.run(connect_and_read(address))
            break
    else:
        print("HM-10 device not found.")


#  CBBB02DA-7D00-0B54-B779-0E73CFF832F9