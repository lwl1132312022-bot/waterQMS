#include "services/water_quality_service.h"

#include "utils/filter.h"

#include <stdio.h>
#include <string.h>

#define SMOOTH_ALPHA_TDS    0.4f
#define SMOOTH_ALPHA_PH     0.3f
#define SMOOTH_ALPHA_TEMP   0.2f
#define QUICK_START_COUNT   5U

void WaterQualityService_Init(WaterDisplayState *state)
{
    if (state == 0) {
        return;
    }

    state->tds_display = 0.0f;
    state->ph_display = 7.0f;
    state->temp_display = 25.0f;
    state->boot_counter = 0;
}

void WaterQualityService_UpdateDisplay(WaterDisplayState *state, const TempSensorState *temp, const TdsPhSensorState *tds_ph)
{
    if (state == 0 || temp == 0 || tds_ph == 0) {
        return;
    }

    if (state->boot_counter < QUICK_START_COUNT) {
        if (!tds_ph->err_tds) {
            state->tds_display = tds_ph->raw_tds;
        }
        if (!tds_ph->err_ph) {
            state->ph_display = tds_ph->raw_ph;
        }
        state->temp_display = temp->current_temp_c;
        ++state->boot_counter;
        return;
    }

    if (!tds_ph->err_tds) {
        state->tds_display = (state->tds_display == 0.0f)
                                 ? tds_ph->raw_tds
                                 : Filter_Smooth(state->tds_display, tds_ph->raw_tds, SMOOTH_ALPHA_TDS);
    }

    if (!tds_ph->err_ph) {
        state->ph_display = (state->ph_display == 7.0f)
                                ? tds_ph->raw_ph
                                : Filter_Smooth(state->ph_display, tds_ph->raw_ph, SMOOTH_ALPHA_PH);
    }

    state->temp_display = Filter_Smooth(state->temp_display, temp->current_temp_c, SMOOTH_ALPHA_TEMP);
}

void WaterQualityService_BuildReport(char *out_buf, size_t out_len,
                                     const WaterDisplayState *display,
                                     const TempSensorState *temp,
                                     const TdsPhSensorState *tds_ph,
                                     const TurbiditySensorState *turb)
{
    char temp_str[16];
    char ph_str[16];
    char tds_str[16];
    char turb_str[16];
    char water_quality[20];

    if (temp->available) {
        snprintf(temp_str, sizeof(temp_str), "%5.1f C", display->temp_display);
    } else {
        snprintf(temp_str, sizeof(temp_str), "  ERROR");
    }

    if (!tds_ph->err_ph) {
        snprintf(ph_str, sizeof(ph_str), "%5.2f", display->ph_display);
    } else {
        snprintf(ph_str, sizeof(ph_str), "ERROR");
    }

    if (!tds_ph->err_tds) {
        snprintf(tds_str, sizeof(tds_str), "%5.0f ppm", display->tds_display);
    } else {
        snprintf(tds_str, sizeof(tds_str), "ERROR    ");
    }

    if (!turb->err_turb) {
        snprintf(turb_str, sizeof(turb_str), "%3lu.%lu NTU",
                 (unsigned long)(turb->turbidity_compensated_x10 / 10U),
                 (unsigned long)(turb->turbidity_compensated_x10 % 10U));
    } else {
        snprintf(turb_str, sizeof(turb_str), "ERROR      ");
    }

    if (!temp->available || turb->err_turb || tds_ph->err_ph || tds_ph->err_tds) {
        strcpy(water_quality, "SENSOR ERR");
    } else {
        if (turb->turbidity_compensated_x10 < 50U) {
            strcpy(water_quality, "EXCELLENT");
        } else if (turb->turbidity_compensated_x10 < 100U) {
            strcpy(water_quality, "GOOD");
        } else if (turb->turbidity_compensated_x10 < 300U) {
            strcpy(water_quality, "MODERATE");
        } else {
            strcpy(water_quality, "POOR");
        }
    }

    snprintf(out_buf, out_len,
             "\r\n=== Water Quality Report ===\r\n"
             " Temp      : %s\r\n"
             " pH Value  : %s\r\n"
             " TDS       : %s\r\n"
             " Turbidity : %s (%s)\r\n"
             "============================\r\n",
             temp_str,
             ph_str,
             tds_str,
             turb_str,
             water_quality);
}

void WaterQualityService_BuildKeyValueReport(char *out_buf, size_t out_len,
                                             const WaterDisplayState *display,
                                             const TempSensorState *temp,
                                             const TdsPhSensorState *tds_ph,
                                             const TurbiditySensorState *turb)
{
    uint32_t turb_state;
    float turb_ntu;

    if (turb->turbidity_compensated_x10 < 50U) {
        turb_state = 1U;
    } else if (turb->turbidity_compensated_x10 < 100U) {
        turb_state = 2U;
    } else if (turb->turbidity_compensated_x10 < 300U) {
        turb_state = 3U;
    } else {
        turb_state = 4U;
    }

    turb_ntu = (float)turb->turbidity_compensated_x10 / 10.0f;

    snprintf(out_buf, out_len,
             "PH=%.2f,TDS=%.0f,Temperature=%.1f,Turbidity=%.1f,Turbidity_state=%lu",
             display->ph_display,
             display->tds_display,
             display->temp_display,
             turb_ntu,
             (unsigned long)turb_state);
}
