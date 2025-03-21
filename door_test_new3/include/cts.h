/** @file
 *  @brief CTS Service sample
 */

/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/bluetooth/services/hrs.h>
#include <zephyr/bluetooth/services/ias.h>
#ifdef __cplusplus
extern "C" {
#endif

void cts_init(void);
void cts_notify(void);
void hrmc_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value);

#ifdef __cplusplus
}
#endif
