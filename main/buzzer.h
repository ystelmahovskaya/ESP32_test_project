#ifndef BUZZER_H
#define BUZZER_H

#define BUZZER_PIN GPIO_NUM_6

void buzzer_init();
void buzzer_play_tone(int frequency, int duration_ms);
void stop_buzzer(void);

#endif //BUZZER_H