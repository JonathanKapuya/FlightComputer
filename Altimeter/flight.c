#include <math.h>
#include "flight.h"

double pressure_to_altitude(double pa, double p0) {
    return 44330 * (1 - pow(pa / p0, 1 / 5.255));
}

void flight_init(flight_t *f, flight_config_t cfg) {
    *f = (flight_t){0}; //set every field to 0
    f->cfg = cfg;
    f->state = PAD;
}

const char *flight_state_name(flight_state_t s) {
    switch (s) {
        case PAD:     return "PAD";
        case ASCENT:  return "ASCENT";
        case APOGEE:  return "APOGEE";
        case DESCENT: return "DESCENT";
        case LANDED:  return "LANDED";
    }
    return "?";
}

uint32_t flight_event_ms(const flight_t *f) {
    switch (f->state) {
        case ASCENT: return f->launch_ms;
        case APOGEE: return f->apogee_ms;
        case LANDED: return f->touchdown_ms;
        default:     return 0; //PAD and DESCENT dont have their own event
    }
}

bool flight_update(flight_t *f, uint32_t now_ms, double alt_m) {
    flight_state_t before = f->state; //save it so we can tell if it changed

    //first reading ever = where the ground is
    if (!f->have_ground) {
        f->ground = alt_m;
        f->have_ground = true;
    }
    double agl = alt_m - f->ground; //height above the pad

    //speed: compare now to the reading from 10 readings ago
    int oldest = f->hist_i; //this slot has the oldest reading (we're about to overwrite it)
    if (f->hist_count == VEL_N && now_ms != f->hist_ms[oldest])
        f->vel = (alt_m - f->hist_alt[oldest]) * 1000.0 / (now_ms - f->hist_ms[oldest]); //meters / seconds
    f->hist_alt[f->hist_i] = alt_m; //save this reading
    f->hist_ms[f->hist_i] = now_ms;
    f->hist_i = (f->hist_i + 1) % VEL_N; //next slot, goes back to 0 after 9
    if (f->hist_count < VEL_N) f->hist_count++;

    switch (f->state) {
    case PAD:
        if (fabs(f->vel) <= f->cfg.still_mps) f->last_still_ms = now_ms; //not moving yet

        if (agl > f->cfg.launch_m) { //we went up, launch
            f->state = ASCENT;
            f->launch_ms = f->last_still_ms; //launch = last time we were still, not now
            f->max_agl = agl;
            f->max_ms = now_ms;
        } else {
            //still sitting there, so let the ground number slowly follow the weather drift
            f->ground += f->cfg.ground_alpha * (alt_m - f->ground);
        }
        break;

    case ASCENT:
        if (agl > f->max_agl) { //new highest point
            f->max_agl = agl;
            f->max_ms = now_ms;
        } else if (agl < f->max_agl - f->cfg.apogee_drop_m) { //fell 1 m below the top, so the top is over
            f->state = APOGEE;
            f->apogee_ms = f->max_ms; //use when we were actually at the top
        }
        break;

    case APOGEE:
        //APOGEE only lasts one reading, then we're coming down
        f->state = DESCENT;
        f->still = false;
        break;

    case DESCENT:
        if (fabs(f->vel) > f->cfg.still_mps) {
            f->still = false; //moving
        } else if (!f->still) {
            f->still = true; //just stopped, start timing
            f->still_start_ms = now_ms;
        } else if (now_ms - f->still_start_ms >= f->cfg.still_ms &&
                   agl < f->cfg.land_max_m) { //stopped for 2 s and near the ground
            f->state = LANDED;
            f->touchdown_ms = f->still_start_ms; //touchdown = when we stopped, not now
        }
        break;

    case LANDED:
        break; //stay landed forever
    }
    return f->state != before;
}
