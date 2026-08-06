#ifndef QOI_FORMAT_CODEC_QOI_H_
#define QOI_FORMAT_CODEC_QOI_H_

#include "utils.h"

constexpr uint8_t QOI_OP_INDEX_TAG = 0x00;
constexpr uint8_t QOI_OP_DIFF_TAG  = 0x40;
constexpr uint8_t QOI_OP_LUMA_TAG  = 0x80;
constexpr uint8_t QOI_OP_RUN_TAG   = 0xc0; 
constexpr uint8_t QOI_OP_RGB_TAG   = 0xfe;
constexpr uint8_t QOI_OP_RGBA_TAG  = 0xff;
constexpr uint8_t QOI_PADDING[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u};
constexpr uint8_t QOI_MASK_2 = 0xc0;

bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace = 0);
bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace);

inline void UpdateHistory(uint8_t history[64][4], uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int idx = QoiColorHash(r, g, b, a);
    history[idx][0] = r;
    history[idx][1] = g;
    history[idx][2] = b;
    history[idx][3] = a;
}

bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace) {
    if (channels != 3 && channels != 4) return false;
    if (width == 0 || height == 0) return false;
    uint64_t px_num = (uint64_t)width * (uint64_t)height;
    if (px_num > 400000000) return false;

    // qoi-header
    QoiWriteChar('q');
    QoiWriteChar('o');
    QoiWriteChar('i');
    QoiWriteChar('f');
    QoiWriteU32(width);
    QoiWriteU32(height);
    QoiWriteU8(channels);
    QoiWriteU8(colorspace);

    uint8_t history[64][4];
    memset(history, 0, sizeof(history));

    uint8_t r, g, b, a;
    a = 255u;
    uint8_t pre_r = 0u, pre_g = 0u, pre_b = 0u, pre_a = 255u;
    int run = 0;
    bool first = true;

    for (uint64_t i = 0; i < px_num; ++i) {
        r = QoiReadU8();
        g = QoiReadU8();
        b = QoiReadU8();
        if (channels == 4) a = QoiReadU8();

        if (!first && r == pre_r && g == pre_g && b == pre_b && a == pre_a) {
            run++;
            if (run == 62 || i == px_num - 1) {
                QoiWriteU8(QOI_OP_RUN_TAG | (run - 1));
                // Update history for each pixel in the run
                int idx = QoiColorHash(r, g, b, a);
                for (int k = 0; k < run; ++k) {
                    history[idx][0] = r;
                    history[idx][1] = g;
                    history[idx][2] = b;
                    history[idx][3] = a;
                }
                run = 0;
            }
        } else {
            if (run > 0) {
                QoiWriteU8(QOI_OP_RUN_TAG | (run - 1));
                // Update history for each pixel in the run
                int idx = QoiColorHash(pre_r, pre_g, pre_b, pre_a);
                for (int k = 0; k < run; ++k) {
                    history[idx][0] = pre_r;
                    history[idx][1] = pre_g;
                    history[idx][2] = pre_b;
                    history[idx][3] = pre_a;
                }
                run = 0;
            }

            int index_pos = QoiColorHash(r, g, b, a);
            if (history[index_pos][0] == r &&
                history[index_pos][1] == g &&
                history[index_pos][2] == b &&
                history[index_pos][3] == a) {
                QoiWriteU8(QOI_OP_INDEX_TAG | index_pos);
            } else {
                int dr = (int)r - (int)pre_r;
                int dg = (int)g - (int)pre_g;
                int db = (int)b - (int)pre_b;
                int da = (int)a - (int)pre_a;

                if (a == pre_a) {
                    if (dr >= -2 && dr <= 1 && dg >= -2 && dg <= 1 && db >= -2 && db <= 1) {
                        QoiWriteU8(QOI_OP_DIFF_TAG | ((dr + 2) << 4) | ((dg + 2) << 2) | (db + 2));
                    } else {
                        int dg_r = dr - dg;
                        int dg_b = db - dg;
                        if (dg >= -32 && dg <= 31 && dg_r >= -8 && dg_r <= 7 && dg_b >= -8 && dg_b <= 7) {
                            QoiWriteU8(QOI_OP_LUMA_TAG | (dg + 32));
                            QoiWriteU8(((dg_r + 8) << 4) | (dg_b + 8));
                        } else {
                            QoiWriteU8(QOI_OP_RGB_TAG);
                            QoiWriteU8(r);
                            QoiWriteU8(g);
                            QoiWriteU8(b);
                        }
                    }
                } else {
                    QoiWriteU8(QOI_OP_RGBA_TAG);
                    QoiWriteU8(r);
                    QoiWriteU8(g);
                    QoiWriteU8(b);
                    QoiWriteU8(a);
                }
            }
            // Update history for this pixel
            history[index_pos][0] = r;
            history[index_pos][1] = g;
            history[index_pos][2] = b;
            history[index_pos][3] = a;
            first = false;
        }

        pre_r = r;
        pre_g = g;
        pre_b = b;
        pre_a = a;
    }

    if (run > 0) {
        QoiWriteU8(QOI_OP_RUN_TAG | (run - 1));
        int idx = QoiColorHash(pre_r, pre_g, pre_b, pre_a);
        for (int k = 0; k < run; ++k) {
            history[idx][0] = pre_r;
            history[idx][1] = pre_g;
            history[idx][2] = pre_b;
            history[idx][3] = pre_a;
        }
    }

    for (int i = 0; i < 8; ++i) {
        QoiWriteU8(QOI_PADDING[i]);
    }
    return true;
}

bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace) {
    char c1 = QoiReadChar();
    char c2 = QoiReadChar();
    char c3 = QoiReadChar();
    char c4 = QoiReadChar();
    if (c1 != 'q' || c2 != 'o' || c3 != 'i' || c4 != 'f') return false;

    width = QoiReadU32();
    height = QoiReadU32();
    channels = QoiReadU8();
    colorspace = QoiReadU8();

    if (channels != 3 && channels != 4) return false;
    if (colorspace > 1) return false;
    if (width == 0 || height == 0) return false;
    uint64_t px_num = (uint64_t)width * (uint64_t)height;
    if (px_num > 400000000) return false;

    uint8_t history[64][4];
    memset(history, 0, sizeof(history));

    uint8_t r = 0u, g = 0u, b = 0u, a = 255u;

    for (uint64_t i = 0; i < px_num; ++i) {
        if (std::cin.eof()) return false;
        uint8_t tag = QoiReadU8();

        if (tag == QOI_OP_RGB_TAG) {
            if (std::cin.eof()) return false;
            r = QoiReadU8();
            if (std::cin.eof()) return false;
            g = QoiReadU8();
            if (std::cin.eof()) return false;
            b = QoiReadU8();
        } else if (tag == QOI_OP_RGBA_TAG) {
            if (std::cin.eof()) return false;
            r = QoiReadU8();
            if (std::cin.eof()) return false;
            g = QoiReadU8();
            if (std::cin.eof()) return false;
            b = QoiReadU8();
            if (std::cin.eof()) return false;
            a = QoiReadU8();
        } else {
            uint8_t op = tag & QOI_MASK_2;
            if (op == QOI_OP_INDEX_TAG) {
                uint8_t idx = tag & 0x3f;
                r = history[idx][0];
                g = history[idx][1];
                b = history[idx][2];
                a = history[idx][3];
            } else if (op == QOI_OP_DIFF_TAG) {
                int dr = ((tag >> 4) & 0x03) - 2;
                int dg = ((tag >> 2) & 0x03) - 2;
                int db = (tag & 0x03) - 2;
                r = (uint8_t)((int)r + dr);
                g = (uint8_t)((int)g + dg);
                b = (uint8_t)((int)b + db);
            } else if (op == QOI_OP_LUMA_TAG) {
                if (std::cin.eof()) return false;
                uint8_t byte2 = QoiReadU8();
                int dg = (tag & 0x3f) - 32;
                int dr_dg = ((byte2 >> 4) & 0x0f) - 8;
                int db_dg = (byte2 & 0x0f) - 8;
                r = (uint8_t)((int)r + dg + dr_dg);
                g = (uint8_t)((int)g + dg);
                b = (uint8_t)((int)b + dg + db_dg);
            } else if (op == QOI_OP_RUN_TAG) {
                int run_len = (tag & 0x3f) + 1;
                for (int j = 0; j < run_len; ++j) {
                    QoiWriteU8(r);
                    QoiWriteU8(g);
                    QoiWriteU8(b);
                    if (channels == 4) QoiWriteU8(a);
                    // Update history for this pixel
                    int idx = QoiColorHash(r, g, b, a);
                    history[idx][0] = r;
                    history[idx][1] = g;
                    history[idx][2] = b;
                    history[idx][3] = a;
                    if (j < run_len - 1) {
                        ++i;
                        if (i >= px_num) return false;
                    }
                }
                // Continue loop; already output all run pixels
                continue;
            } else {
                return false;
            }
        }

        QoiWriteU8(r);
        QoiWriteU8(g);
        QoiWriteU8(b);
        if (channels == 4) QoiWriteU8(a);

        int idx = QoiColorHash(r, g, b, a);
        history[idx][0] = r;
        history[idx][1] = g;
        history[idx][2] = b;
        history[idx][3] = a;
    }

    for (int i = 0; i < 8; ++i) {
        if (std::cin.eof()) return false;
        if (QoiReadU8() != QOI_PADDING[i]) return false;
    }
    return true;
}

#endif
