/*
 * zhihu_sailfish - MD5 + SM4-CBC + x-zse-96 signature.
 * Ported from zhihu_web (web/js/md5.js, zse96.js), originally from
 * huamurui/zhihu-minus-minus (GPL-3.0).
 */
#include "zse96.h"

#include <QStringList>
#include <cmath>
#include <cstring>

namespace Zse96 {

const char *const ZSE_VERSION = "101_3_3.0";

// ---------------------------------------------------------------------- MD5

namespace {

const int MD5_SHIFT[64] = {
    7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
    5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
    4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
    6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21
};

quint32 rotl32(quint32 v, int b)
{
    return (v << b) | (v >> (32 - b));
}

// K[i] = floor(abs(sin(i + 1)) * 2^32)
struct Md5Tables {
    quint32 k[64];
    Md5Tables()
    {
        for (int i = 0; i < 64; ++i) {
            k[i] = static_cast<quint32>(std::floor(std::fabs(std::sin(i + 1.0)) * 4294967296.0));
        }
    }
};

const Md5Tables &md5Tables()
{
    static Md5Tables t;
    return t;
}

QByteArray md5Digest(const QByteArray &data)
{
    const quint32 *K = md5Tables().k;
    QByteArray buffer = data;
    const quint64 bitLength = static_cast<quint64>(data.size()) * 8ull;
    buffer.append(static_cast<char>(0x80));
    while ((buffer.size() % 64) != 56) {
        buffer.append(static_cast<char>(0x00));
    }
    for (int i = 0; i < 8; ++i) {
        buffer.append(static_cast<char>((bitLength >> (8 * i)) & 0xff));
    }

    quint32 a0 = 0x67452301u, b0 = 0xefcdab89u, c0 = 0x98badcfeu, d0 = 0x10325476u;
    const uchar *ptr = reinterpret_cast<const uchar *>(buffer.constData());
    const int blocks = buffer.size() / 64;

    for (int blk = 0; blk < blocks; ++blk) {
        quint32 m[16];
        for (int i = 0; i < 16; ++i) {
            const uchar *p = ptr + blk * 64 + i * 4;
            m[i] = static_cast<quint32>(p[0]) | (static_cast<quint32>(p[1]) << 8)
                 | (static_cast<quint32>(p[2]) << 16) | (static_cast<quint32>(p[3]) << 24);
        }
        quint32 a = a0, b = b0, c = c0, d = d0;
        for (int i = 0; i < 64; ++i) {
            quint32 f;
            int g;
            if (i < 16) {
                f = (b & c) | (~b & d);
                g = i;
            } else if (i < 32) {
                f = (d & b) | (~d & c);
                g = (5 * i + 1) % 16;
            } else if (i < 48) {
                f = b ^ c ^ d;
                g = (3 * i + 5) % 16;
            } else {
                f = c ^ (b | ~d);
                g = (7 * i) % 16;
            }
            const quint32 sum = a + f + K[i] + m[g];
            const int s = MD5_SHIFT[i];
            const quint32 tmp = d;
            d = c;
            c = b;
            b = b + rotl32(sum, s);
            a = tmp;
        }
        a0 += a;
        b0 += b;
        c0 += c;
        d0 += d;
    }

    QByteArray out;
    out.reserve(16);
    const quint32 words[4] = { a0, b0, c0, d0 };
    for (int w = 0; w < 4; ++w) {
        for (int byte = 0; byte < 4; ++byte) {
            out.append(static_cast<char>((words[w] >> (byte * 8)) & 0xff));
        }
    }
    return out;
}

QString toHex(const QByteArray &digest)
{
    static const char *HEX = "0123456789abcdef";
    QString hex;
    hex.reserve(digest.size() * 2);
    for (int i = 0; i < digest.size(); ++i) {
        const uchar b = static_cast<uchar>(digest.at(i));
        hex.append(QLatin1Char(HEX[b >> 4]));
        hex.append(QLatin1Char(HEX[b & 0x0f]));
    }
    return hex;
}

// --------------------------------------------------------------------- SM4

const qint32 ZK[32] = {
    1170614578, 1024848638, 1413669199, -343334464, -766094290, -1373058082,
    -143119608, -297228157, 1933479194, -971186181, -406453910, 460404854,
    -547427574, -1891326262, -1679095901, 2119585428, -2029270069, 2035090028,
    -1521520070, -5587175, -77751101, -2094365853, -1243052806, 1579901135,
    1321810770, 456816404, -1391643889, -229302305, 330002838, -788960546,
    363569021, -1947871109
};

const quint8 ZB[256] = {
    20, 223, 245, 7, 248, 2, 194, 209, 87, 6, 227, 253, 240, 128, 222, 91, 237, 9,
    125, 157, 230, 93, 252, 205, 90, 79, 144, 199, 159, 197, 186, 167, 39, 37,
    156, 198, 38, 42, 43, 168, 217, 153, 15, 103, 80, 189, 71, 191, 97, 84, 247,
    95, 36, 69, 14, 35, 12, 171, 28, 114, 178, 148, 86, 182, 32, 83, 158, 109, 22,
    255, 94, 238, 151, 85, 77, 124, 254, 18, 4, 26, 123, 176, 232, 193, 131, 172,
    143, 142, 150, 30, 10, 146, 162, 62, 224, 218, 196, 229, 1, 192, 213, 27, 110,
    56, 231, 180, 138, 107, 242, 187, 54, 120, 19, 44, 117, 228, 215, 203, 53,
    239, 251, 127, 81, 11, 133, 96, 204, 132, 41, 115, 73, 55, 249, 147, 102, 48,
    122, 145, 106, 118, 74, 190, 29, 16, 174, 5, 177, 129, 63, 113, 99, 31, 161,
    76, 246, 34, 211, 13, 60, 68, 207, 160, 65, 111, 82, 165, 67, 169, 225, 57,
    112, 244, 155, 51, 236, 200, 233, 58, 61, 47, 100, 137, 185, 64, 17, 70, 234,
    163, 219, 108, 170, 166, 59, 149, 52, 105, 24, 212, 78, 173, 45, 0, 116, 226,
    119, 136, 206, 135, 175, 195, 25, 92, 121, 208, 126, 139, 3, 75, 141, 21, 130,
    98, 241, 40, 154, 66, 184, 49, 181, 46, 243, 88, 101, 183, 8, 23, 72, 188,
    104, 179, 210, 134, 250, 201, 164, 89, 216, 202, 220, 50, 221, 152, 140, 33,
    235, 214
};

const char *const ALPHABET = "6fpLRqJO8M/c3jnYxFkUVC4ZIG12SiH=5v0mXDazWBTsuw7QetbKdoPyAl+hN9rgE";

const quint8 KEY16[16] = {
    0x30, 0x35, 0x39, 0x30, 0x35, 0x33, 0x66, 0x37,
    0x64, 0x31, 0x35, 0x65, 0x30, 0x31, 0x64, 0x37
};

quint32 substitute(quint32 value)
{
    const quint32 rotated =
        (static_cast<quint32>(ZB[(value >> 24) & 0xff]) << 24)
        | (static_cast<quint32>(ZB[(value >> 16) & 0xff]) << 16)
        | (static_cast<quint32>(ZB[(value >> 8) & 0xff]) << 8)
        | static_cast<quint32>(ZB[value & 0xff]);
    return rotated ^ rotl32(rotated, 2) ^ rotl32(rotated, 10) ^ rotl32(rotated, 18) ^ rotl32(rotated, 24);
}

QByteArray encryptBlock(const QByteArray &block)
{
    quint32 state[36];
    for (int i = 0; i < 4; ++i) {
        const uchar *p = reinterpret_cast<const uchar *>(block.constData()) + i * 4;
        state[i] = static_cast<quint32>(p[0]) | (static_cast<quint32>(p[1]) << 8)
                 | (static_cast<quint32>(p[2]) << 16) | (static_cast<quint32>(p[3]) << 24);
    }
    for (int i = 0; i < 32; ++i) {
        state[i + 4] = state[i] ^ substitute(state[i + 1] ^ state[i + 2] ^ state[i + 3]
                                             ^ static_cast<quint32>(ZK[i]));
    }
    QByteArray out(16, '\0');
    uchar *o = reinterpret_cast<uchar *>(out.data());
    for (int i = 0; i < 4; ++i) {
        const quint32 v = state[35 - i];
        o[i * 4 + 0] = static_cast<uchar>(v & 0xff);
        o[i * 4 + 1] = static_cast<uchar>((v >> 8) & 0xff);
        o[i * 4 + 2] = static_cast<uchar>((v >> 16) & 0xff);
        o[i * 4 + 3] = static_cast<uchar>((v >> 24) & 0xff);
    }
    return out;
}

QByteArray sm4Cbc(const QByteArray &plain)
{
    QByteArray padded = plain;
    const int pad = 16 - (plain.size() % 16);
    padded.append(QByteArray(pad, static_cast<char>(pad)));

    QByteArray cipher;
    cipher.reserve(padded.size());

    QByteArray first(16, '\0');
    for (int i = 0; i < 16; ++i) {
        first[i] = static_cast<char>(static_cast<uchar>(padded.at(i)) ^ KEY16[i] ^ 42);
    }
    QByteArray previous = encryptBlock(first);
    cipher.append(previous);
    for (int offset = 16; offset < padded.size(); offset += 16) {
        QByteArray block(16, '\0');
        for (int j = 0; j < 16; ++j) {
            block[j] = static_cast<char>(static_cast<uchar>(padded.at(offset + j))
                                         ^ static_cast<uchar>(previous.at(j)));
        }
        previous = encryptBlock(block);
        cipher.append(previous);
    }
    return cipher;
}

QString customEncode(const QByteArray &bytes)
{
    const int paddedLength = ((bytes.size() + 2) / 3) * 3;
    QByteArray data = bytes;
    data.append(QByteArray(paddedLength - bytes.size(), '\0'));

    QString out;
    int counter = 0;
    for (int p = data.size() - 1; p >= 0; p -= 3) {
        quint32 value = 0;
        const quint32 m0 = static_cast<quint32>(58 >> (8 * (counter % 4))) & 0xffu;
        ++counter;
        value |= (static_cast<uchar>(data.at(p)) ^ m0) & 0xffu;
        const quint32 m1 = static_cast<quint32>(58 >> (8 * (counter % 4))) & 0xffu;
        ++counter;
        value |= ((static_cast<uchar>(data.at(p - 1)) ^ m1) & 0xffu) << 8;
        const quint32 m2 = static_cast<quint32>(58 >> (8 * (counter % 4))) & 0xffu;
        ++counter;
        value |= ((static_cast<uchar>(data.at(p - 2)) ^ m2) & 0xffu) << 16;

        out.append(QLatin1Char(ALPHABET[value & 63]));
        out.append(QLatin1Char(ALPHABET[(value >> 6) & 63]));
        out.append(QLatin1Char(ALPHABET[(value >> 12) & 63]));
        out.append(QLatin1Char(ALPHABET[(value >> 18) & 63]));
    }
    return out;
}

} // namespace

// ---------------------------------------------------------------- public API

QString md5Hex(const QString &text)
{
    return md5Hex(text.toUtf8());
}

QString md5Hex(const QByteArray &bytes)
{
    return toHex(md5Digest(bytes));
}

QString sign96(const QString &path, const QString &dc0)
{
    const QString source = QString::fromLatin1(ZSE_VERSION) + QLatin1Char('+') + path
                           + QLatin1Char('+') + dc0;
    const QString digest = md5Hex(source);
    const QByteArray encoded = digest.toUtf8(); // hex + % only, so ASCII-safe

    QByteArray plain;
    plain.reserve(2 + encoded.size());
    plain.append(static_cast<char>(12));
    plain.append(static_cast<char>(0x00));
    plain.append(encoded);

    return QStringLiteral("2.0_") + customEncode(sm4Cbc(plain));
}

} // namespace Zse96
