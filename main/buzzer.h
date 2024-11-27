#ifndef BUZZER_H
#define BUZZER_H

// Musical note frequencies in Hz (example for one octave)
#define NOTE_C4 261
#define NOTE_D4 294
#define NOTE_E4 329
#define NOTE_F4 349
#define NOTE_G4 392
#define NOTE_A4 440
#define NOTE_B4 466
#define NOTE_C5 523

// Function to play a melody on the buzzer
void buzzer_init();
void buzzer_play_tone(int frequency, int duration_ms);
void stop_buzzer(void);

// Define the buzzer GPIO pin
#define BUZZER_PIN GPIO_NUM_6


#endif // BUZZER_H