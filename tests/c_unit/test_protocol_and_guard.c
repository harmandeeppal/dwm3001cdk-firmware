#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "comp971_config_shared.h"
#include "comp971_flash_guard.h"
#include "comp971_telemetry_protocol.h"
#include "qerr.h"

extern enum qerr qflash_write(uint32_t dst_addr, void *src_addr, uint32_t size);

/* Exact IEEE 802.3 CRC32 algorithm used in comp971_uwb_official_fira.c. */
static uint32_t calc_crc32(const uint8_t *data, size_t length)
{
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < length; ++i)
    {
        crc ^= data[i];
        for (int j = 0; j < 8; ++j)
        {
            if (crc & 1U)
            {
                crc = (crc >> 1) ^ 0xEDB88320U;
            }
            else
            {
                crc = crc >> 1;
            }
        }
    }
    return ~crc;
}

static void test_qflash_ram_guard(void)
{
    uint8_t payload[16];
    memset(payload, 0xA5, sizeof(payload));

    assert(comp971_flash_guard_blocked_write_count() == 0U);
    assert(qflash_write(0x0007E000U, payload, (uint32_t)sizeof(payload)) == QERR_SUCCESS);
    assert(comp971_flash_guard_blocked_write_count() == 1U);
    for (size_t i = 0; i < sizeof(payload); ++i)
    {
        assert(payload[i] == 0xA5U);
    }

    assert(qflash_write(0x0007F000U, NULL, 0U) == QERR_SUCCESS);
    assert(comp971_flash_guard_blocked_write_count() == 2U);
}

static void test_crc32_vectors(void)
{
    static const uint8_t vector[] = "123456789";
    assert(calc_crc32(vector, 9U) == 0xCBF43926U);
    assert(calc_crc32(vector, 0U) == 0x00000000U);
}

static void test_protocol_abi_offsets(void)
{
    assert(offsetof(struct comp971_imu_batch_v1, samples) == 8U);
    assert(offsetof(struct comp971_star_ranges_v1, block_index) == 8U);
    assert(offsetof(struct comp971_star_ranges_v1, pairs) == 12U);
    assert(sizeof(struct comp971_star_range_entry_v1) == 4U);
    assert(offsetof(struct comp971_stall_snapshot_v1, crc32) == 52U);
}

static void test_uwb_slot_margin_config(void)
{
    /* D-03 regression: 3600 RSTU = 3.0 ms/slot (1200 RSTU == 1.0 ms). */
    const uint32_t round_duration_ms =
        ((uint32_t)COMP971_CONFIG_ROUND_DURATION_SLOTS *
         (uint32_t)COMP971_CONFIG_SLOT_DURATION_RSTU) /
        1200U;
    assert(COMP971_CONFIG_SLOT_DURATION_RSTU >= 3600U);
    assert(round_duration_ms < COMP971_CONFIG_BLOCK_DURATION_MS);
}

int main(void)
{
    test_qflash_ram_guard();
    test_crc32_vectors();
    test_protocol_abi_offsets();
    test_uwb_slot_margin_config();
    printf("PASS: c_unit test_protocol_and_guard (4/4 suites)\n");
    return 0;
}
