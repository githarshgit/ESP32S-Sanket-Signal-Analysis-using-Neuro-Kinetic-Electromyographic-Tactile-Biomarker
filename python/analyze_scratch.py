import csv
from collections import Counter

# Load the csv using standard csv reader
file_path = '/Users/harsh_here_/Desktop/Xiao_Monitoring_App/Python/trinetra_converted.csv'

timestamps = []
with open(file_path, 'r') as f:
    reader = csv.reader(f)
    header = next(reader)
    # find index of timestamp_ms
    ts_idx = header.index('timestamp_ms')
    for row in reader:
        if row:
            timestamps.append(int(row[ts_idx]))

# Calculate differences
diffs = []
for i in range(1, len(timestamps)):
    diffs.append(timestamps[i] - timestamps[i-1])

diff_counts = Counter(diffs)

print("Unique differences (in ms) and their frequencies (top 20):")
for diff, count in diff_counts.most_common(20):
    print(f"Interval: {diff} ms, Count: {count}")

total_packets = len(timestamps)
if total_packets > 0:
    duration_ms = timestamps[-1] - timestamps[0]
    duration_sec = duration_ms / 1000.0
    overall_fps = total_packets / duration_sec if duration_sec > 0 else 0
    avg_interval = sum(diffs) / len(diffs) if diffs else 0
    print(f"\nTotal packets: {total_packets}")
    print(f"Start timestamp: {timestamps[0]} ms")
    print(f"End timestamp: {timestamps[-1]} ms")
    print(f"Duration: {duration_ms} ms ({duration_sec:.3f} seconds)")
    print(f"Overall average frequency: {overall_fps:.2f} Hz")
    print(f"Average interval: {avg_interval:.2f} ms")
else:
    print("No packets found.")
