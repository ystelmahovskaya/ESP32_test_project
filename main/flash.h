#ifndef FLASH_H
#define FLASH_H

void write_string_to_nvs(const char *namespace, const char *key, const char *value);
char* read_string_from_nvs(const char *namespace, const char *key);

#endif // FLASH_H