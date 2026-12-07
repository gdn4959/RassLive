#pragma once
// Rass Live v3.0 - ALL APPLIED - لا فراغات
#define FW_VERSION "3.0"
#define DEVICE_NAME "Rass Live"
#define ASSISTANT_PHRASE "انا معك يا ام سلطان"
#define TFT_BL_PIN 21
#define I2S_DIN 22
#define I2S_BCLK 26
#define I2S_LRCLK 25
#define SCREEN_W 320
#define SCREEN_H 240
// === الطقس - Open-Meteo - مجاني بدون مفتاح ===
#define WEATHER_URL "https://api.open-meteo.com/v1/forecast?latitude=25.924&longitude=43.505&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,wind_direction_10m,precipitation_probability&hourly=temperature_2m,precipitation_probability,weather_code&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max,weather_code&timezone=Asia%2FRiyadh&forecast_days=7"
// === الصلاة - Aladhan - مجاني بدون مفتاح ===
#define PRAYER_URL "https://api.aladhan.com/v1/timingsByCity?city=Ar%20Rass&country=Saudi%20Arabia&method=4"
// === القرآن - alquran.cloud / cdn.islamic.network ===
#define QURAN_API "https://api.alquran.cloud/v1/quran/ar.alafasy"
// القراء الستة - روابط CDN حقيقية بصيغة: https://cdn.islamic.network/quran/audio-surah/{reader}/{surah}.mp3
// 128=مشاري العفاسي, 64=عبدالباسط, 128? mapped below
#define READER_COUNT 6
// === الراديو - 3 محطات فقط ===
#define RADIO_COUNT 3
// === المساعد - خدمة وسيطة آمنة - يضبط الرابط والمفتاح من الجوال فقط، لا مفتاح في الكود ===
#define AI_DEFAULT_URL "https://api.openai.com/v1/chat/completions"
// === التحكم عن بعد - MQTT صادر آمن فقط، لا منفذ مباشر ===
#define MQTT_BROKER "mqtt.rass.live"
#define MQTT_PORT 8883
// INMP441 DEFERRED - NOT IN THIS RELEASE
