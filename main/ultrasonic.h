#ifndef ULTRASONIC_H 
#define ULTRASONIC_H

typedef void (*distance_callback_t)(float distance);
void ultrasonic_sensor_init();
void ultrasonic_sensor_read(distance_callback_t callback);


#define TRIG_PIN GPIO_NUM_12
#define ECHO_PIN GPIO_NUM_10

#endif // ULTRASONIC_H