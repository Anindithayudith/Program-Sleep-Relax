#include "QRCodeTFT.h"

QRCodeTFT::QRCodeTFT(TFT_eSPI &display)
  : tft(display) {}

bool QRCodeTFT::drawCentered(
  const char *text,
  const char *title,
  int scale
) {
  bool ok = qrcodegen_encodeText(
    text,
    tempBuffer,
    qrcode,
    qrcodegen_Ecc_LOW,
    qrcodegen_VERSION_MIN,
    qrcodegen_VERSION_MAX,
    qrcodegen_Mask_AUTO,
    true
  );
  if (!ok) return false;

  int size = qrcodegen_getSize(qrcode);

  const int quietModules = 4;
  int quietPx = quietModules * scale;
  int qrPx = size * scale;
  int border = 3;

  int totalSize = qrPx + quietPx * 2 + border * 2;

  int titleHeight = title ? 24 : 0;

  int x0 = (tft.width()  - totalSize) / 2;
  int y0 = (tft.height() - totalSize) / 2 + titleHeight / 2;

  tft.fillScreen(TFT_WHITE);

  // ====== JUDUL ======
  if (title) {
    int x = (tft.width() - tft.textWidth(title))/ 2;
    int y = y0 - 20;

    tft.setFreeFont(&FreeSans9pt7b);
    tft.setTextColor(TFT_BLACK, TFT_WHITE);
    tft.drawString(title, x, y);
  }

  // ====== BORDER ======
  tft.drawRect(x0, y0, totalSize, totalSize, TFT_BLACK);

  // ====== QUIET ZONE (putih) ======
  tft.fillRect(
    x0 + border,
    y0 + border,
    totalSize - border * 2,
    totalSize - border * 2,
    TFT_WHITE
  );

  // ====== QR CODE ======
  int qrX = x0 + border + quietPx;
  int qrY = y0 + border + quietPx;

  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      if (qrcodegen_getModule(qrcode, x, y)) {
        tft.fillRect(
          qrX + x * scale,
          qrY + y * scale,
          scale,
          scale,
          TFT_BLACK
        );
      }
    }
  }

  return true;
}

bool QRCodeTFT::drawAt(int x, int y, const char *text, int scale) {

  bool ok = qrcodegen_encodeText(
    text,
    tempBuffer,
    qrcode,
    qrcodegen_Ecc_LOW,
    qrcodegen_VERSION_MIN,
    qrcodegen_VERSION_MAX,
    qrcodegen_Mask_AUTO,
    true
  );
  if (!ok) return false;

  int size = qrcodegen_getSize(qrcode);

  // background
  int qrSizePx = size * scale;
  tft.fillRect(x - 4, y - 4, qrSizePx + 8, qrSizePx + 8, TFT_WHITE);

  for (int yy = 0; yy < size; yy++) {
    for (int xx = 0; xx < size; xx++) {
      if (qrcodegen_getModule(qrcode, xx, yy)) {
        tft.fillRect(
          x + xx * scale,
          y + yy * scale,
          scale,
          scale,
          TFT_BLACK
        );
      }
    }
  }

  return true;
}
