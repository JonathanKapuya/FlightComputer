//replay.c: runs an old log through the same flight.c the pico runs, but on the laptop.
//it redoes altitude from the pressure column, so it works on old logs too (even the broken stairwell one)
//
//build: cc -O2 -o tools/replay tools/replay.c Altimeter/flight.c -lm
//run:   ./tools/replay tools/log_2026-11-10_14-35.csv
//prints every state change and makes <log>_replay.csv that plot.py can graph
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Altimeter/flight.h"

#define ALPHA 0.1 //same smoothing as Altimeter.c

//which column number has this name (like "pressure_pa")
static int find_col(char *header, const char *name) {
    int i = 0;
    for (char *tok = strtok(header, ",\r\n"); tok; tok = strtok(NULL, ",\r\n"), i++)
        if (strcmp(tok, name) == 0) return i;
    return -1;
}

//grab the number in column col of a csv line
static double get_col(const char *line, int col) {
    const char *p = line;
    for (int i = 0; i < col && p; i++) {
        p = strchr(p, ',');
        if (p) p++;
    }
    return p ? atof(p) : 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s log.csv\n", argv[0]);
        return 1;
    }
    FILE *in = fopen(argv[1], "r");
    if (!in) { perror(argv[1]); return 1; }

    char line[256], hdr[256];
    if (!fgets(line, sizeof line, in)) return 1;
    strcpy(hdr, line); int c_time = find_col(hdr, "time_ms");
    strcpy(hdr, line); int c_pa = find_col(hdr, "pressure_pa");
    if (c_time < 0 || c_pa < 0) { fprintf(stderr, "need time_ms and pressure_pa columns\n"); return 1; }

    char outname[512];
    snprintf(outname, sizeof outname, "%.*s_replay.csv", (int)(strlen(argv[1]) - 4), argv[1]);
    FILE *out = fopen(outname, "w");
    char evname[600];
    snprintf(evname, sizeof evname, "%.*s_events.csv", (int)(strlen(outname) - 4), outname);
    FILE *ev = fopen(evname, "w"); //real event times, so plot.py draws the lines in the right spot
    fprintf(ev, "event,time_ms\n");
    fprintf(out, "time_ms,altitude_raw,altitude_m,vel_mps,state\n");

    //p0 = average of the first 10 pressures, same as the pico
    double p0 = 0;
    long start = ftell(in);
    for (int n = 0; n < 10 && fgets(line, sizeof line, in); n++) p0 += get_col(line, c_pa) / 10;
    fseek(in, start, SEEK_SET);

    flight_t fl;
    flight_init(&fl, FLIGHT_CONFIG_ELEVATOR);
    bool have_smooth = false;
    double smooth = 0;
    uint32_t t0 = 0, now = 0;
    bool first = true;

    while (fgets(line, sizeof line, in)) {
        now = (uint32_t)get_col(line, c_time);
        if (first) { t0 = now; first = false; }
        double alt = pressure_to_altitude(get_col(line, c_pa), p0);
        if (alt > 10000 || alt < -10000) continue;
        if (!have_smooth) { smooth = alt; have_smooth = true; }
        smooth += ALPHA * (alt - smooth);

        if (flight_update(&fl, now, smooth) && fl.state != DESCENT) {
            printf("%-8s happened at %5.1f s, noticed at %5.1f s\n", flight_state_name(fl.state),
                   (flight_event_ms(&fl) - t0) / 1000.0, (now - t0) / 1000.0);
            fprintf(ev, "%s,%u\n", flight_state_name(fl.state), flight_event_ms(&fl));
        }
        fprintf(out, "%u,%.3f,%.3f,%.3f,%s\n", now, alt, smooth, fl.vel, flight_state_name(fl.state));
    }
    fclose(in);
    fclose(out);
    fclose(ev);

    printf("\nfinal state: %s\n", flight_state_name(fl.state));
    if (fl.state >= ASCENT) printf("launch:    %7.1f s\n", (fl.launch_ms - t0) / 1000.0);
    if (fl.state >= APOGEE) printf("apogee:    %7.1f s  (%.2f m)\n", (fl.apogee_ms - t0) / 1000.0, fl.max_agl);
    if (fl.state == LANDED) printf("touchdown: %7.1f s\n", (fl.touchdown_ms - t0) / 1000.0);
    printf("wrote %s and %s\n", outname, evname);
    return 0;
}
