#pragma once

struct QRcode {
    int width;
    unsigned char *data;
};

enum { QR_ECLEVEL_L, QR_MODE_8 };

inline QRcode *QRcode_encodeString(const char *, int, int, int, int)
{
    return nullptr;
}

inline void QRcode_free(QRcode *) { }
