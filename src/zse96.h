/*
 * zhihu_sailfish - MD5 (RFC 1321) + SM4-CBC + x-zse-96 signature
 *
 * Ported from the desktop build (zhihu_web/src/web/js/md5.js and zse96.js),
 * which were themselves ported from zhihu-minus-minus (GPL-3.0).
 *
 * Zhihu signs requests with  x-zse-96 = "2.0_" + customEncode(SM4-CBC(MD5(src)))
 * where  src = "101_3_3.0" + "+" + path+query + "+" + d_c0
 */
#ifndef ZSE96_H
#define ZSE96_H

#include <QString>
#include <QByteArray>

namespace Zse96 {

/** MD5 of the UTF-8 bytes of text, as lowercase hex. */
QString md5Hex(const QString &text);

/** MD5 of raw bytes, as lowercase hex. */
QString md5Hex(const QByteArray &bytes);

/**
 * Build the x-zse-96 header value.
 * @param path request path including query, e.g. "/api/v4/me?include=x"
 * @param dc0  value of the d_c0 cookie
 */
QString sign96(const QString &path, const QString &dc0);

/** Version string for x-zse-93. */
extern const char *const ZSE_VERSION;

} // namespace Zse96

#endif // ZSE96_H
