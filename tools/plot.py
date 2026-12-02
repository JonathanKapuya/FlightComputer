import sys
import os
import csv
import matplotlib.pyplot as plt

def main():

    filename = sys.argv[1] #call python3 plot.py log.csv means log.csv is argv[1]

    times = []
    alts = []
    raws = []
    states = []
    with open (filename) as f:
        reader = csv.DictReader(f) #reads each line as a dictionary
        for row in reader:
            times.append((float(row["time_ms"])/1000)) #ms to s
            alts.append(float(row["altitude_m"]))
            if "altitude_raw" in row: #newer logs also have raw altitude and state
                raws.append(float(row["altitude_raw"]))
            if "state" in row:
                states.append(row["state"])

    start = times[0]
    for i in range(len(times)):
        times[i] -= start #start time may not be 0

    if raws:
        plt.plot(times, raws, color="lightgray", label="raw")
    plt.plot(times, alts, label="smoothed")

    #dashed line + label at each event. the _events.csv file has the real times
    events = []
    ev_name = filename.replace(".csv", "_events.csv")
    if os.path.exists(ev_name):
        with open(ev_name) as f:
            for row in csv.DictReader(f):
                events.append((row["event"], float(row["time_ms"]) / 1000 - start))
    else: #no events file, use where the state column changes (this is when it was noticed, so a bit late)
        for i in range(1, len(states)):
            if states[i] != states[i - 1] and states[i] != "DESCENT":
                events.append((states[i], times[i]))

    for name, t in events:
        plt.axvline(t, color="gray", linestyle="--", linewidth=0.8)
        plt.text(t, max(alts), " " + name, rotation=90, va="top", fontsize=8)

    plt.xlabel("Time (s)")
    plt.ylabel("Altitude (m)")
    plt.grid(True)
    if raws:
        plt.legend(loc="center left")
    plt.savefig(filename.replace(".csv", ".png"), dpi=150)
    plt.show()




if __name__ == "__main__":
    main()
