//flight.h: the state machine. no pico stuff in here so the same code also runs on the laptop (tools/replay.c)
#ifndef FLIGHT_H
#define FLIGHT_H

#include <stdint.h>
#include <stdbool.h>

#define VEL_N 10 //speed = how much altitude changed over the last 10 readings (about 1 sec)

typedef enum { PAD, ASCENT, APOGEE, DESCENT, LANDED } flight_state_t; //PAD is 0, ASCENT is 1, etc

//all the numbers that decide when to switch states. heights are meters above the ground
typedef struct {
    double launch_m;      //go up more than this -> ASCENT
    double apogee_drop_m; //drop this far below the highest point -> APOGEE
    double still_mps;     //slower than this (m/s) counts as not moving
    uint32_t still_ms;    //have to not move for this long to count as landed
    double land_max_m;    //only count as landed if lower than this
    double ground_alpha;  //how fast the ground number follows weather drift while on the pad
} flight_config_t;

//numbers for an elevator/stairs test (one floor is about 3 m)
#define FLIGHT_CONFIG_ELEVATOR ((flight_config_t){ \
    .launch_m = 2.0, .apogee_drop_m = 1.0, .still_mps = 0.5, \
    .still_ms = 2000, .land_max_m = 2.0, .ground_alpha = 0.005 })

//everything the state machine needs to remember between readings
typedef struct {
    flight_config_t cfg;
    flight_state_t state;
    bool have_ground;         //false until we get the first reading
    double ground;            //altitude of the pad. keeps updating while on the pad
    double max_agl;           //highest we've been so far (above ground)
    uint32_t max_ms;          //when we were at the highest point
    double hist_alt[VEL_N];   //last 10 altitudes, used for speed
    uint32_t hist_ms[VEL_N];  //last 10 times
    int hist_i;               //where the next reading goes in the arrays
    int hist_count;           //how many readings are saved so far (max 10)
    double vel;               //up/down speed in m/s. + is up, - is down
    bool still;               //true when we're not moving
    uint32_t still_start_ms;  //when we stopped moving
    uint32_t last_still_ms;   //last time we weren't moving on the pad
    uint32_t launch_ms;       //when we started going up (not when we noticed)
    uint32_t apogee_ms;       //when we were at the top (not when we noticed)
    uint32_t touchdown_ms;    //when we stopped moving (not when we noticed)
} flight_t;

double pressure_to_altitude(double pa, double p0);
void flight_init(flight_t *f, flight_config_t cfg);
bool flight_update(flight_t *f, uint32_t now_ms, double alt_m); //give it one reading, returns true if the state changed
const char *flight_state_name(flight_state_t s); //turns PAD into "PAD" so we can print it
uint32_t flight_event_ms(const flight_t *f); //real time of the event that started the current state

#endif
