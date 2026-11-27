
import struct
import csv
import os

#Configuration 
INPUT_BIN_FILE = "BIN_FILE.bin"
OUTPUT_CSV_FILE = f"{INPUT_BIN_FILE}.csv"


PACKET_FORMAT = "<Qf6hfiii" 
PACKET_SIZE = struct.calcsize(PACKET_FORMAT)

HEADERS = [
    "timestamp_ms", "seconds", 
    "accX", "accY", "accZ", 
    "gyroX", "gyroY", "gyroZ", 
    "bpm", "beatAvg", "gsr", "emg"
]

def convert_bin_to_csv():
    if not os.path.exists(INPUT_BIN_FILE):
        print(f"Error: {INPUT_BIN_FILE} not found in the current directory.")
        return

    print(f"Reading {INPUT_BIN_FILE} ({PACKET_SIZE} bytes per packet)...")
    packet_count = 0
    
    with open(INPUT_BIN_FILE, "rb") as bin_file, open(OUTPUT_CSV_FILE, "w", newline="") as csv_file:
        writer = csv.writer(csv_file)
        writer.writerow(HEADERS)
        
        while True:
            chunk = bin_file.read(PACKET_SIZE)
            if len(chunk) < PACKET_SIZE:
                break 
                
            unpacked_data = struct.unpack(PACKET_FORMAT, chunk)
            
            timestamp_ms = unpacked_data[0]
            seconds = round(unpacked_data[1], 3)
            accX, accY, accZ = unpacked_data[2], unpacked_data[3], unpacked_data[4]
            gyroX, gyroY, gyroZ = unpacked_data[5], unpacked_data[6], unpacked_data[7]
            bpm = round(unpacked_data[8], 1)
            beatAvg = unpacked_data[9]
            gsr = unpacked_data[10]
            emg = unpacked_data[11]
            
            writer.writerow([
                timestamp_ms, seconds, 
                accX, accY, accZ, 
                gyroX, gyroY, gyroZ, 
                bpm, beatAvg, gsr, emg
            ])
            
            packet_count += 1

    print(f"Success! Converted {packet_count} packets into '{OUTPUT_CSV_FILE}'.")

convert_bin_to_csv()