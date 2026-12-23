
#include <SPI.h>
#include <SD.h>

#define SD_CS   5
#define SD_SCK  18
#define SD_MISO 19
#define SD_MOSI 23

void deleteFileIfExists(const char *filename) {
  if (SD.exists(filename)) {
    if (SD.remove(filename)) {
      Serial.print("[DELETED] ");
      Serial.println(filename);
    } else {
      Serial.print("[FAILED] ");
      Serial.println(filename);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  if (!SD.begin(SD_CS, SPI, 1000000)) {
    Serial.println("[ERROR] SD card initialization failed!");
    return;
  }

  Serial.println("Starting ESP32 storage cleanup...");

  // Delete all 50 Telegram queue files
  for (int i = 0; i < 50; i++) {
    char filename[12];
    sprintf(filename, "/Q%02d.TXT", i);
    deleteFileIfExists(filename);
  }

  // Delete ESP32 log files
  deleteFileIfExists("/EVENTS.CSV");
  deleteFileIfExists("/COLDCHAIN.CSV");
  deleteFileIfExists("/PENDING.TXT");

  Serial.println("CLEANUP COMPLETE.");
  Serial.println("Raspberry Pi files and partitions were not targeted.");

  SD.end();
}

void loop() {
}
