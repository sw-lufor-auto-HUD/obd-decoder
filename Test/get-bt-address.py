import bluetooth

print("Scanning for devices...")
devices = bluetooth.discover_devices(lookup_names=True)

for addr, name in devices:
    print(f"Device: {name}, Address: {addr}")
