#ifndef QRCODE_TFT_H
#define QRCODE_TFT_H

#include <TFT_eSPI.h>
#include "qrcodegen.h"

class QRCodeTFT {
public:
  QRCodeTFT(TFT_eSPI &display);

  bool drawCentered(
    const char *text,
    const char *title = nullptr,
    int scale = 4);

  bool drawAt(
    int x,
    int y,
    const char *text,
    int scale = 4);

private:
  TFT_eSPI &tft;
  uint8_t qrcode[qrcodegen_BUFFER_LEN_MAX];
  uint8_t tempBuffer[qrcodegen_BUFFER_LEN_MAX];
};

#endif
