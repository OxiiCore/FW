/**
 ******************************************************************************
 * @file    BLE_lock_control.h
 * @author  Sharitek Co.,LTD.
 * @date    December 2024
 * @brief   BLE Lock Control Callbacks and State Management
 ******************************************************************************
 */
#ifndef BLE_LOCK_CONTROL_H
#define BLE_LOCK_CONTROL_H

#include "BLE_lock_client.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize lock control callbacks
 * This function sets up all callbacks for BLE Lock Client
 */
void BLE_LockControl_init(void);

/**
 * @brief Get current lock connection state
 * @return true if connected, false otherwise
 */
bool BLE_LockControl_isConnected(void);

/**
 * @brief Get current lock connecting state
 * @return true if connecting, false otherwise
 */
bool BLE_LockControl_isConnecting(void);

#ifdef __cplusplus
}
#endif

#endif /* BLE_LOCK_CONTROL_H */

