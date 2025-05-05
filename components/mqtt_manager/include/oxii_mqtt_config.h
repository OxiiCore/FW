#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// AWS MQTT Configuration
#define AWS_IOT_ENDPOINT "atun55ecc1yka-ats.iot.ap-southeast-1.amazonaws.com"
#define AWS_IOT_PORT 8883


// MQTT Topics
#define AWS_IOT_TOPIC_PUBLISH "oxii/device/data"
#define AWS_IOT_TOPIC_SUBSCRIBE "oxii/device/command"

#ifdef __cplusplus
}
#endif
