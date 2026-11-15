// ZeroTrustUSB: developed with ChatGPT assistance.
// Adafruit #2050 has onboard auto-reset; no ESP32 reset wire is assumed.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>
#include <ctype.h>
#include <string.h>

namespace {
constexpr int8_t CS_PIN = 10, DC_PIN = 11, RST_PIN = -1;
constexpr uint32_t SPI_HZ = 4000000, COLOR_HOLD_MS = 1500;
constexpr int16_t TITLE_CANVAS_W = 360, TITLE_CANVAS_H = 48;
Adafruit_HX8357 tft(&SPI, CS_PIN, DC_PIN, RST_PIN, HX8357D);
GFXcanvas1 titleCanvas(TITLE_CANVAS_W, TITLE_CANVAS_H);
const uint16_t colors[] = {HX8357_RED, HX8357_GREEN, HX8357_BLUE};
const char *const colorNames[] = {"RED", "GREEN", "BLUE"};
uint8_t rotation = 1, colorIndex = 0;
bool cycling = false;
uint32_t colorShownAt = 0;
char command[16] = {};
size_t commandLength = 0;
bool discardCommand = false;

void centerText(const char *text, int16_t y, uint8_t size, uint16_t color) {
  tft.setTextSize(size);
  tft.setTextColor(color);
  int16_t x1, y1;
  uint16_t width, height;
  tft.getTextBounds(text, 0, y, &x1, &y1, &width, &height);
  tft.setCursor((tft.width() - int16_t(width)) / 2 - x1, y);
  tft.print(text);
}

void drawForwardTestTitle() {
  // The panel's known-good rotation 1 mirrors its physical X direction.
  // Render the title normally off-screen, then mirror its X positions while
  // copying the canvas into the already-working controller configuration.
  titleCanvas.fillScreen(0);
  titleCanvas.setTextWrap(false);
  titleCanvas.setTextSize(5);
  titleCanvas.setTextColor(1);
  const char *title = "TFT TEST OK";
  int16_t x1, y1;
  uint16_t textW, textH;
  titleCanvas.getTextBounds(title, 0, 0, &x1, &y1, &textW, &textH);
  titleCanvas.setCursor((TITLE_CANVAS_W - int16_t(textW)) / 2 - x1,
                        (TITLE_CANVAS_H - int16_t(textH)) / 2 - y1);
  titleCanvas.print(title);

  const int16_t originX = (tft.width() - TITLE_CANVAS_W) / 2;
  const int16_t originY = 136;
  // Copy contiguous lit pixels as horizontal runs. Each destination X is
  // reversed relative to the canvas, compensating only for the observed
  // horizontal mirror while avoiding any raw controller-register override.
  for (int16_t y = 0; y < TITLE_CANVAS_H; ++y) {
    int16_t x = 0;
    while (x < TITLE_CANVAS_W) {
      while (x < TITLE_CANVAS_W && !titleCanvas.getPixel(x, y)) ++x;
      const int16_t runStart = x;
      while (x < TITLE_CANVAS_W && titleCanvas.getPixel(x, y)) ++x;
      if (runStart == x) continue;
      const int16_t runLength = x - runStart;
      const int16_t reversedX = tft.width() - (originX + x);
      tft.drawFastHLine(reversedX, originY + y, runLength, HX8357_WHITE);
    }
  }
  Serial.println("[TFT] GFXcanvas1 software mirror test drawn: TFT TEST OK");
}

void showText() {
  cycling = false;
  tft.fillScreen(HX8357_BLACK);
  tft.setTextWrap(false);
  const int16_t w = tft.width(), h = tft.height();
  tft.drawRect(0, 0, w, h, HX8357_WHITE);
  tft.drawRect(3, 3, w - 6, h - 6, HX8357_CYAN);
  // Distinct corner markers plus labels reveal rotation, clipping and mirroring.
  tft.fillRect(8, 8, 12, 12, HX8357_RED);
  tft.fillRect(w - 20, 8, 12, 12, HX8357_GREEN);
  tft.fillRect(8, h - 20, 12, 12, HX8357_BLUE);
  tft.fillRect(w - 20, h - 20, 12, 12, HX8357_YELLOW);
  drawForwardTestTitle();
  Serial.printf("[TFT] Text/border/corner drawing commands sent | rotation=%u | logical size=%dx%d; inspect physical screen\n",
                unsigned(rotation), int(w), int(h));
}

void showColor() {
  tft.fillScreen(colors[colorIndex]);
  colorShownAt = millis(); // Hold starts AFTER the full-screen SPI transfer.
  Serial.printf("[TFT] Full-screen %s requested; hold %lu ms\n", colorNames[colorIndex], (unsigned long)COLOR_HOLD_MS);
}

void startColors() {
  cycling = true;
  colorIndex = 0;
  showColor();
}

void help() {
  Serial.println("Complete-line commands (Enter): colors | text | rotate | h");
  Serial.println("colors: red/green/blue, 1.5 s each, then text; text: cancel sequence and draw text");
  Serial.println("rotate: next orientation (0..3) and redraw text; h: help");
  Serial.println("Initialization/drawing completion does NOT prove physical display operation.");
}

void runCommand() {
  command[commandLength] = '\0';
  char *start = command;
  while (*start == ' ' || *start == '\t') ++start;
  char *end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
  if (!strcmp(start, "colors")) startColors();
  else if (!strcmp(start, "text")) showText();
  else if (!strcmp(start, "rotate")) {
    rotation = (rotation + 1) % 4;
    tft.setRotation(rotation);
    showText();
  } else if (!strcmp(start, "h")) help();
  else if (*start) Serial.println("Unknown command; send h + Enter");
}
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nAdafruit #2050 HX8357D TFT ONLY | Serial 115200");
  Serial.println("Wiring: VIN->3V3 GND->GND MOSI->GPIO16 SCK/CLK->GPIO17 MISO->GPIO18 CS->GPIO10 D/C->GPIO11");
  Serial.println("RST=-1: NO ESP32 reset wire; relies on #2050 onboard auto-reset and driver software reset.");
  Serial.println("PHYSICAL CHECK: SPI requires IM2 solder jumper closed OR IM2 tied to board 3Vo; not verified by code.");
  Serial.println("Touch/SD/all other modules disconnected. No Wi-Fi or other module initialization.");
  digitalWrite(CS_PIN, HIGH);
  pinMode(CS_PIN, OUTPUT);
  SPI.begin(17, 18, 16, CS_PIN);
  Serial.printf("[TFT] Sending HX8357D initialization | hardware SPI requested=%lu Hz | MODE0\n", (unsigned long)SPI_HZ);
  tft.begin(SPI_HZ); // void API: no success response or automatic hardware detection.
  tft.setRotation(rotation);
  Serial.println("[TFT] Initialization commands sent; NOT confirmation of panel response. Please inspect colors/text.");
  help();
  startColors();
}

void loop() {
  unsigned budget = 32;
  while (budget-- && Serial.available()) {
    const char c = char(Serial.read());
    if (c == '\r' || c == '\n') {
      if (discardCommand) Serial.println("Command too long; ignored. Send h + Enter");
      else if (commandLength) runCommand();
      commandLength = 0;
      discardCommand = false;
    } else if (!discardCommand) {
      if (commandLength < sizeof(command) - 1)
        command[commandLength++] = char(tolower(static_cast<unsigned char>(c)));
      else discardCommand = true;
    }
  }
  if (cycling && uint32_t(millis() - colorShownAt) >= COLOR_HOLD_MS) {
    if (++colorIndex < sizeof(colors) / sizeof(colors[0])) showColor();
    else showText();
  }
  delay(1);
}
