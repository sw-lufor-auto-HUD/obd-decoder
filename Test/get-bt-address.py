import asyncio
from bleak import BleakScanner, BleakClient

async def scan_bluetooth_devices():
    devices = await BleakScanner.discover()
    for device in devices:
        print(f"Device: {device.name}, Address: {device.address}")
    return devices

async def list_services(address):
    async with BleakClient(address) as client:
        print(f"Connected to {address}")
        services = await client.get_services()
        for service in services:
            print(f"Service: {service.uuid}")
            for characteristic in service.characteristics:
                print(f"  Characteristic: {characteristic.uuid}")

if __name__ == "__main__":
    devices = asyncio.run(scan_bluetooth_devices())
    for device in devices:
        if device.name and "HMSoft" in device.name:
            address = device.address
            asyncio.run(list_services(address))
            break
