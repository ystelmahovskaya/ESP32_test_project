This project is a monitoring system built on the ESP32 platform, combining motion detection, distance measurement, sound alerts and text information on lcd screen.

The PIR sensor detects movement, and when no motion is detected, the device enters light sleep mode to save energy. When system is awake the ultrasonic sensor measures distance. Alerts trigger based on configurable thresholds, including warning and critical levels. A buzzer and LCD display provide feedback to the user

Manual control via start and stop buttons. The last measured distance is stored in nflash (NVS) and can be retrieved after a reboot. Value presented to user when restarting the system.

Watchdog is implemented to monitor tasks.

