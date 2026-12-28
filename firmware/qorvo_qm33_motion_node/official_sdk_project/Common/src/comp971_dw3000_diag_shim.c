/*
 * In-repo DW3000/interface diagnostic instrumentation shim (D-10).
 *
 * Keeps stock Qorvo QM33 SDK 1.1.1 completely unmodified by defining the
 * diagnostic globals referenced by comp971_uwb_official_fira.c and
 * populating them via GNU ld --wrap hooks with zero extra SPI transactions
 * on the time-critical delayed-TX path.
 */
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#include "deca_interface.h"

volatile uint32_t g_dw3000_tx_count = 0U;
volatile uint32_t g_dw3000_tx_hpdwarn_count = 0U;
volatile int32_t g_dw3000_last_tx_diff = 0;
volatile int32_t g_dw3000_min_tx_diff = INT32_MAX;
volatile uint32_t g_dw3000_late_tx_count = 0U;
volatile uint8_t g_dw3000_last_tx_status = 0U;
volatile uint8_t g_dw3000_last_tx_fastcmd = 0U;
volatile uint8_t g_dw3000_last_tx_mode = 0U;
volatile uint8_t g_dw3000_last_tx_result = 0U;
volatile uint8_t g_dw3000_last_tx_hpdwarn_seen = 0U;
volatile uint32_t g_dw3000_last_tx_sys_state = 0U;
volatile uint32_t g_dw3000_last_tx_seq = 0U;
volatile uint32_t g_interface_tx_count = 0U;
volatile uint32_t g_interface_rx_count = 0U;

extern int32_t __real_interface_tx_frame(struct dwchip_s *dw, uint8_t *data,
                                         size_t len,
                                         struct dw_tx_frame_info_s *info);
extern int32_t __real_interface_rx_enable(struct dwchip_s *dw,
                                          struct dw_rx_frame_info_s *info);

int32_t __wrap_interface_tx_frame(struct dwchip_s *dw, uint8_t *data,
                                  size_t len, struct dw_tx_frame_info_s *info)
{
    int32_t ret;

    g_interface_tx_count++;
    g_dw3000_tx_count++;
    g_dw3000_last_tx_seq++;
    g_dw3000_last_tx_mode =
        (info != NULL) ? (uint8_t)(info->flag & 0xFFU) : 0U;

    ret = __real_interface_tx_frame(dw, data, len, info);

    g_dw3000_last_tx_result = (uint8_t)((uint32_t)ret & 0xFFU);
    if (ret != 0)
    {
        g_dw3000_late_tx_count++;
        g_dw3000_tx_hpdwarn_count++;
        g_dw3000_last_tx_hpdwarn_seen = 1U;
    }
    else
    {
        g_dw3000_last_tx_hpdwarn_seen = 0U;
    }

    return ret;
}

int32_t __wrap_interface_rx_enable(struct dwchip_s *dw,
                                   struct dw_rx_frame_info_s *info)
{
    g_interface_rx_count++;
    return __real_interface_rx_enable(dw, info);
}
