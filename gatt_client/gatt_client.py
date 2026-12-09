'''
Constants & Configuration
'''

import psutil
import pynvml
import struct
import bleak
from bleak.exc import BleakError
import time
import asyncio
import ctypes
from ctypes import wintypes
import platform
import cpuinfo

TARGET_DEVICE_NAME = "EiE 6248 Hardware Monitor" # Match the Zephyr config

# Sent in place of a metric we couldn't read, so the board shows "N/A" (matches BLE_NO_DATA in ble_peripheral.h)
BLE_NO_DATA = 0xFFFFFFFF

# Map the C macros to Python string constants (format: "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx")
CHAR_UUID_SERVICE = "01928374-1234-5678-1234-56789abcdef0"
CHAR_UUID_SCALAR = "01928374-1234-5678-1234-56789abcdef1"
CHAR_UUID_NETWORK = "01928374-1234-5678-1234-56789abcdef2"
CHAR_UUID_PERCENT = "01928374-1234-5678-1234-56789abcdef3"
CHAR_UUID_SYSTEM_DETAILS = "01928374-1234-5678-1234-56789abcdef4"
CHAR_UUID_CPU_DETAILS = "01928374-1234-5678-1234-56789abcdef5"
CHAR_UUID_GPU_DETAILS = "01928374-1234-5678-1234-56789abcdef6"

# Define the shared memory name to obtain motherboard sensor data from HWiNFO64
shm_name = "Global\\HWiNFO_SENS_SM2"

# Tell Python how to call the Windows functions that open and read HWiNFO's shared memory
FILE_MAP_READ = 4 # Windows' code for "read-only access"
kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

kernel32.OpenFileMappingW.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.LPCWSTR]
kernel32.OpenFileMappingW.restype = wintypes.HANDLE

kernel32.MapViewOfFile.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, ctypes.c_size_t]
kernel32.MapViewOfFile.restype = ctypes.c_void_p

kernel32.UnmapViewOfFile.argtypes = [ctypes.c_void_p]
kernel32.UnmapViewOfFile.restype = wintypes.BOOL

kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
kernel32.CloseHandle.restype = wintypes.BOOL

# Initialize pynvml and grab the handle for the primary GPU which we want to read (GPU0)
try:
    pynvml.nvmlInit()
    gpu_handle = pynvml.nvmlDeviceGetHandleByIndex(0)
except Exception as e:
    print(f"Couldn't find NVIDIA GPU: {e}")
    gpu_handle = None

# Global variables to keep track of network download and upload activity (since starting this script, NOT since computer boot-up)
last_net_bytes_recv = psutil.net_io_counters().bytes_recv
last_net_bytes_sent = psutil.net_io_counters().bytes_sent 
last_net_time = time.time()

'''
Hardware Acquisition Functions
'''

def read_hwinfo_shared_memory():
    # Ask Windows to open the existing shared memory block (read-only). This works without admin.
    handle = kernel32.OpenFileMappingW(FILE_MAP_READ, False, shm_name)
    if not handle:
        print(f"\nError: couldn't open HWiNFO shared memory (Windows error {ctypes.get_last_error()})")
        print("Please ensure HWiNFO64 is running and 'Shared Memory Support' is enabled.")
        return None, None, None # Return three values as typically we'd return CPU clock, temperature and CPU package power

    # Make the block's contents visible in our program's memory. view is the address where they start.
    view = kernel32.MapViewOfFile(handle, FILE_MAP_READ, 0, 0, 0)
    if not view:
        print(f"\nError: couldn't read HWiNFO shared memory (Windows error {ctypes.get_last_error()})")
        kernel32.CloseHandle(handle) # The block was opened, so release it before leaving
        return None, None, None
    
    try:
        # Parse the SM2 (shared memory) header
        # L = 32-bit unsigned int, Q = 64-bit unsigned int
        # We need to parse this header as it contains details of which exact bytes in this shared memory bytestream represent the sensor data we want

        # The header has the following format due to the C++ definition of the HWiNFO64 shared memory block as follows:
        '''
        typedef struct _HWiNFO_SENSORS_SHARED_MEM2 {
            DWORD  dwSignature;             // Magic number to verify HWiNFO
            DWORD  dwVersion;               // Shared memory version
            DWORD  dwRevision;              // Shared memory revision
            __int64 poll_time;              // Timestamp of the last sensor poll
            DWORD  dwOffsetOfSensorSection; // Memory offset where sensor names start
            DWORD  dwSizeOfSensorElement;   // Size in bytes of one sensor element
            DWORD  dwNumSensorElements;     // Total number of sensors
            DWORD  dwOffsetOfReadingSection;// Memory offset where actual sensor information starts
            DWORD  dwSizeOfReadingElement;  // Size in bytes of one reading element struct
            DWORD  dwNumReadingElements;    // Total number of sensors with values to read
        } HWiNFO_SENSORS_SHARED_MEM2;
        '''

        header_format = "<LLLQLLLLLL"
        header_size = struct.calcsize(header_format)
        
        header_data = ctypes.string_at(view, header_size) # Copy the entire SM2 header out of shared memory
        
        # Unpack the raw memory bytestream into distinct sections
        (signature, version, revision, poll_time, 
         offset_sensors, size_sensor, num_sensors, 
         offset_readings, size_reading, num_readings) = struct.unpack(header_format, header_data)
        
        # Validate that we're reading proper HWiNFO data
        if signature == 0x0:
            print("Cannot read HWiNFO shared memory region as it is empty.\n")
            return None, None, None
        
        # Define the Reading Element struct which is the struct WITHIN the shared memory block that contains our actual sensor data that we want to look through
        # 3x uint32 (12b), 2x char[128] (256b), 1x char[16] (16b), 4x double (32b) = 316 bytes total
        # The Reading Element struct holds information pertaining to each sensor and is defined as follows in C++, hence the following formatting:
        '''
        typedef struct _HWiNFO_SENSORS_READING_ELEMENT {
            SENSOR_READING_TYPE tReading; // Enum/DWORD: Type of sensor (Temp, Power, etc.)
            DWORD dwSensorIndex;          // The index of the parent sensor block
            DWORD dwReadingID;            // Unique ID for this specific reading
            char szLabelOrig[128];        // Original label string (e.g., "CPU Package")
            char szLabelUser[128];        // Custom label if renamed by the user
            char szUnit[16];              // Unit string (e.g., "°C", "W", "RPM")
            double Value;                 // Current sensor value
            double ValueMin;              // Minimum recorded value
            double ValueMax;              // Maximum recorded value
            double ValueAvg;              // Average recorded value
        } HWiNFO_SENSORS_READING_ELEMENT;
        '''
        reading_fmt = "<III128s128s16sdddd"
        unpack_size = struct.calcsize(reading_fmt)

        # Sensor Element struct: 2x uint32 (8b), 2x char[128] (256b) = 264 bytes we know about
        sensor_fmt = "<II128s128s"
        sensor_unpack_size = struct.calcsize(sensor_fmt)

        sensor_names = []  # sensor_names[N] will hold the name of sensor number N

        for s in range(num_sensors):                                   
            sensor_address = view + offset_sensors + (s * size_sensor) # go to sensor memory block, read each sensor
            sensor_data = ctypes.string_at(sensor_address, size_sensor)

            (sensor_id, sensor_inst, name_orig_bytes, name_user_bytes) = \
                struct.unpack(sensor_fmt, sensor_data[:sensor_unpack_size]) # only unpack what the format describes

            try:
                sensor_name = name_orig_bytes.decode('utf-8', errors='ignore').split('\x00')[0]
            except:
                sensor_names.append("N/A")
                continue

            sensor_names.append(sensor_name)
        
        cpu_clock = BLE_NO_DATA # Currently represents the average of all core clocks within the CPU
        cpu_temp = BLE_NO_DATA
        cpu_power = BLE_NO_DATA

        # To calculate average of all core clocks
        core_clocks = []

        # max_core_clock = 0

        # Loop through the Reading Element struct to find our CPU temp and package power readings
        for i in range(num_readings):
            reading_address = view + offset_readings + (i * size_reading) # Address of this sensor reading within shared memory
            reading_data = ctypes.string_at(reading_address, size_reading) # Copy the sensor reading out as a raw bytestream

            # Unpack the raw bytestream into distinct values up to the size of each sensor reading (calculated with the formatting)
            (tReading, sensor_idx, reading_id, label_orig_bytes, label_user_bytes, 
            unit_bytes, value, val_min, val_max, val_avg) = struct.unpack(reading_fmt, reading_data[:unpack_size]) 
            
            # Decode the original sensor label and strip the null terminators
            try:
                label_orig = label_orig_bytes.decode('utf-8', errors='ignore').split('\x00')[0]
            except:
                continue

            parent_sensor = sensor_names[sensor_idx] # sensor that the readings are coming from 

            if ("CPU" in parent_sensor):
                # Filter for CPU clock, temperature and package power
                if tReading == 1: # If reading is from a temperature sensor
                    print(f'TEMPERATURE LABEL FOUND: [{label_orig}]')
                    if label_orig in ["CPU Package", "CPU (Tctl/Tdie)"]: # CPU Package for Intel, CPU (Tctl/Tdie) for AMD
                        cpu_temp = value
                elif tReading == 5: # If reading is from a power draw sensor
                    print(f'POWER LABEL FOUND: [{label_orig}]')
                    if label_orig == "CPU Package Power":
                        cpu_power = value
                elif tReading == 6: # If reading is from a core clock sensor
                    print(f'CLOCK LABEL FOUND: [{label_orig}]')
                    cpu_clock = 0 # DO NOT MOVE THIS LINE, or you'll get a divide by zero later

                    # We want to display the average of the individual core clocks that we read
                    if ("P-core" in label_orig or "E-core" in label_orig) and "Clock" in label_orig and "Effective" not in label_orig:
                        # Intel E-core and P-core CPU
                        core_clocks.append(value)
                        # if value > max_core_clock:
                        #     max_core_clock = value

                    elif ("Core" in label_orig and "Clock" in label_orig and "Effective" not in label_orig):
                        # Any other CPU (as far as I know so far, reports will be needed for CPUs not reporting)
                        core_clocks.append(value)
            else:
                continue

    finally:
        # Always release the shared memory, however we leave the try block
        kernel32.UnmapViewOfFile(view)
        kernel32.CloseHandle(handle)

    try: # only works for P-core and E-core Intel CPUs
        for value in core_clocks:
            cpu_clock += value

        cpu_clock = cpu_clock / len(core_clocks) # Get average core clock
    except Exception as e:
        print(f"Error during core clock calculation: {e}")
        cpu_clock = BLE_NO_DATA

    return cpu_clock, cpu_temp, cpu_power


def get_scalar_metrics():
    # Use HWiNFO64 shared memory for CPU Clock/Temp/Power
    # Use pynvml to get GPU Temp
    cpu_clock, cpu_temp, cpu_power = read_hwinfo_shared_memory() # Retrieve instantaneous CPU temperature and package power
    
    # If CPU temp/power is None, then handle it and notify user to run HWiNFO with shared memory support
    if (cpu_clock == None) or (cpu_temp == None) or (cpu_power == None):
        cpu_clock = BLE_NO_DATA
        cpu_temp = BLE_NO_DATA
        cpu_power = BLE_NO_DATA
        print("Failed to access HWiNFO shared memory.\n")

    try:
        gpu_temp = pynvml.nvmlDeviceGetTemperature(gpu_handle, pynvml.NVML_TEMPERATURE_GPU) # Retrieve instantaneous GPU temperature
    except Exception as e:
        print(f"Couldn't get GPU temperature: {e}")
        gpu_temp = BLE_NO_DATA

    print(f'\nRetrieved scalar metrics: CPU Clock ({cpu_clock} MHz), CPU Power ({cpu_power} W), CPU Temp ({cpu_temp}°C), GPU Temp ({gpu_temp}°C)')
    return int(cpu_clock), int(cpu_power), int(cpu_temp), int(gpu_temp)

def get_network_metrics():
    # Use psutil.net_io_counters() to get bytes sent/recv
    # Convert to bits
    global last_net_bytes_recv
    global last_net_bytes_sent
    global last_net_time

    current_time = time.time()
    time_since_last = current_time - last_net_time

    current_bytes_recv_since_last = psutil.net_io_counters().bytes_recv - last_net_bytes_recv
    current_bytes_sent_since_last = psutil.net_io_counters().bytes_sent - last_net_bytes_sent
    
    # The current time and bytes will be the last time and bytes in the next call
    last_net_bytes_recv = psutil.net_io_counters().bytes_recv
    last_net_bytes_sent = psutil.net_io_counters().bytes_sent
    last_net_time = current_time

    down_bytes = (current_bytes_recv_since_last / time_since_last) / (1e3) # Get average download network activity in KB/s since last iteration
    up_bytes = (current_bytes_sent_since_last / time_since_last) / (1e3) # Get average upload network activity in KB/s since last iteration

    print(f'Retrieved network metrics: Network Download ({down_bytes} KB/s), Network Upload ({up_bytes} KB/s)')
    return int(down_bytes), int(up_bytes)

def get_percentage_metrics():
    # Use psutil for CPU % and RAM usage (convert bytes to GB)
    # Use pynvml for GPU %
    cpu_percent = psutil.cpu_percent(interval=None) # Retrieve instantaneous CPU usage percentage
    
    try:
        gpu_util = pynvml.nvmlDeviceGetUtilizationRates(gpu_handle) # Retrieve instantaneous GPU usage percentage
        gpu_percent = gpu_util.gpu
    except(pynvml.NVMLError) as e:
        print(f"Couldn't get GPU usage: {e}")
        gpu_percent = BLE_NO_DATA

    ram_usage_percent = psutil.virtual_memory().percent # Retrieve instantaneous RAM usage in percent

    print(f'Received percentage metrics: CPU Percent ({cpu_percent}%), GPU Percent ({gpu_percent}%), RAM Percent ({ram_usage_percent}%)')
    return int(cpu_percent), int(gpu_percent), int(ram_usage_percent)

def get_computer_details():
    # use platform to get system name
    # use cpuinfo to get CPU name 
    # use pynvml to get GPU name

    system_details = platform.node()
    cpu_details = cpuinfo.get_cpu_info()['brand_raw']

    try:
        gpu_details = pynvml.nvmlDeviceGetName(gpu_handle)
    except Exception as e:
        print(f"Couldn't get GPU name: {e}")
        gpu_details = "Non-NVIDIA GPU"

    return system_details, cpu_details, gpu_details
     
'''
Data Serialization (The "struct" module)
'''
    # Use Python's struct.pack() here. 
    # Your C structs use uint32_t. In Python's struct format characters:
    # '<' means Little-Endian.
    # 'I' means unsigned 32-bit integer.

def pack_metrics_to_bytes(metric_type, data_array):
    # NOTE: the '*' operator before the data_array parameter deconstructs a tuple into individual elements, which is required for struct.pack() to work
    # unless the data_array parameter is a string (which it will be for details) and in that case we don't need to deconstruct it
    if metric_type == "scalar":
        return struct.pack("<IIII", *data_array) # 4 integers = 16 bytes
    if metric_type == "network":
        return struct.pack("<II", *data_array)   # 2 integers = 8 bytes
    if metric_type == "percent":
        return struct.pack("<III", *data_array)  # 3 integers = 12 bytes
    if metric_type == "details":
        return data_array.encode('utf-8')
    else:
        raise ValueError("Unknown metric type")

'''
Asynchronous BLE Main Loop
'''
async def run_ble_client():
    while True: # We want the script to run indefinitely, even between errors, to keep trying to find devices
        # Step 1: Scan for the nRF52840
        device = await bleak.BleakScanner.find_device_by_name(TARGET_DEVICE_NAME)
        
        if device == None:
            print("Device not found.")
            continue

        # Step 2: Establish Connection
        try:
            async with bleak.BleakClient(device) as client:
                print("Connected!")
                system_details, cpu_details, gpu_details = get_computer_details()

                # Pack details
                system_details_bytes = pack_metrics_to_bytes("details", system_details)
                cpu_details_bytes = pack_metrics_to_bytes("details", cpu_details)
                gpu_details_bytes = pack_metrics_to_bytes("details", gpu_details)

                # We only want to send computer details to the server one time per connection
                await client.write_gatt_char(CHAR_UUID_SYSTEM_DETAILS, system_details_bytes, response=False)
                await client.write_gatt_char(CHAR_UUID_CPU_DETAILS, cpu_details_bytes, response=False)
                await client.write_gatt_char(CHAR_UUID_GPU_DETAILS, gpu_details_bytes, response=False)
                
                # Step 3: The infinite transmission loop
                while True:
                    # Gather metrics
                    scalar_data = get_scalar_metrics()
                    network_data = get_network_metrics()
                    percent_data = get_percentage_metrics()
                    
                    # Pack metrics
                    scalar_bytes = pack_metrics_to_bytes("scalar", scalar_data)
                    network_bytes = pack_metrics_to_bytes("network", network_data)
                    percent_bytes = pack_metrics_to_bytes("percent", percent_data)
                    
                    # Send to nRF52840
                    # Use Write Without Response to match Zephyr BT_GATT_CHRC_WRITE_WITHOUT_RESP
                    await client.write_gatt_char(CHAR_UUID_SCALAR, scalar_bytes, response=False)
                    await client.write_gatt_char(CHAR_UUID_PERCENT, percent_bytes, response=False)
                    await client.write_gatt_char(CHAR_UUID_NETWORK, network_bytes, response=False)
                    
                    # Send the metrics every 2 seconds so we don't overwhelm the BLE connection
                    await asyncio.sleep(1)
        except (BleakError, TimeoutError) as e: # if the connection attempt OR gatt writes fail
            print(f"BLE connection lost: {e}")
            continue # try reconnecting

if __name__ == "__main__":
    asyncio.run(run_ble_client())