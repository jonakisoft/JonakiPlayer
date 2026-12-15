#include "UrlValidator.h"

#include <QUrlQuery>
#include <QRegularExpression>
#include <QSet>

namespace Jonaki {

QString UrlValidator::normalizeUrl(const QString& urlStr) {
    return urlStr.trimmed();
}

UrlValidator::ValidationResult UrlValidator::validate(const QString& urlStr, QString* outError) {
    QString trimmed = normalizeUrl(urlStr);
    if (trimmed.isEmpty()) {
        if (outError) *outError = "URL cannot be empty.";
        return ValidationResult::Empty;
    }

    QUrl url(trimmed, QUrl::StrictMode);
    if (!url.isValid() || (url.scheme().isEmpty() && !trimmed.contains("://"))) {
        if (trimmed.contains("://") || (!trimmed.startsWith('.') && !trimmed.startsWith('/') && !trimmed.contains('\\') && trimmed.section('/', 0, 0).contains('.'))) {
            url = QUrl::fromUserInput(trimmed);
        }
        if (!url.isValid()) {
            if (outError) *outError = "Invalid URL format.";
            return ValidationResult::InvalidFormat;
        }
    }

    QString scheme = url.scheme().toLower();
    if (scheme != "http" && scheme != "https" && scheme != "rtmp" && scheme != "rtmps" && scheme != "mms" && scheme != "rtsp") {
        if (outError) *outError = QString("Unsupported URL scheme '%1'. Only HTTP, HTTPS, and streaming protocols are supported.").arg(scheme);
        return ValidationResult::UnsupportedScheme;
    }

    if (url.host().trimmed().isEmpty()) {
        if (outError) *outError = "URL is missing a valid host name.";
        return ValidationResult::MissingHost;
    }

    if (outError) outError->clear();
    return ValidationResult::Valid;
}

bool UrlValidator::isValidMediaUrl(const QString& urlStr, QString* outError) {
    return validate(urlStr, outError) == ValidationResult::Valid;
}

bool UrlValidator::isOpenableStreamUrl(const QString& urlStr, QString* outError) {
    QString trimmed = normalizeUrl(urlStr);
    if (trimmed.isEmpty()) {
        if (outError) *outError = "URL cannot be empty.";
        return false;
    }
    QUrl url(trimmed, QUrl::StrictMode);
    if (!url.isValid() || (url.scheme().isEmpty() && !trimmed.contains("://"))) {
        if (trimmed.contains("://") || (!trimmed.startsWith('.') && !trimmed.startsWith('/') && !trimmed.contains('\\') && trimmed.section('/', 0, 0).contains('.'))) {
            url = QUrl::fromUserInput(trimmed);
        }
        if (!url.isValid()) {
            if (outError) *outError = "Invalid URL format.";
            return false;
        }
    }
    const QString scheme = url.scheme().toLower();
    static const QSet<QString> allowed = {
        "http", "https", "rtmp", "rtmps", "mms", "rtsp",
        "ftp", "ftps", "dav", "davs", "udp", "rtp", "smb"
    };
    if (!allowed.contains(scheme)) {
        if (outError) {
            *outError = QString("Unsupported URL scheme '%1'.").arg(scheme);
        }
        return false;
    }
    if (url.host().trimmed().isEmpty()) {
        if (outError) *outError = "URL is missing a valid host name.";
        return false;
    }
    if (outError) outError->clear();
    return true;
}

bool UrlValidator::isHlsUrl(const QString& urlStr) {
    QString lower = urlStr.toLower();
    return lower.contains(".m3u8");
}

QString UrlValidator::sanitizeForLogging(const QString& urlStr) {
    QUrl url(urlStr.trimmed());
    if (!url.isValid()) {
        return "[Invalid URL]";
    }
    if (!url.userName().isEmpty() || !url.password().isEmpty()) {
        url.setUserName("***");
        url.setPassword("***");
    }

    // Redact sensitive query parameters (AWS, Akamai, CloudFront, GCS, Azure SAS, tokens, credentials)
    if (url.hasQuery()) {
        QUrlQuery query(url.query());
        auto items = query.queryItems(QUrl::FullyDecoded);
        QUrlQuery sanitizedQuery;

        static const QSet<QString> exactSensitiveKeys = {
            "token", "signature", "sig", "auth", "key", "password", "pass", "passwd",
            "secret", "access_token", "auth_token", "api_key", "apikey",
            "credential", "jwt", "session", "session_id", "sessid",
            "hdnts", "hdnea", "hls_token", "aka_token",
            "policy", "key-pair-id", "googleaccessid",
            "se", "sp", "sv", "sr", "st", "sip", "spr", "si", "skoid", "sktid", "skt", "ske", "skv", "sks"
        };

        static const QStringList substringPatterns = {
            "token", "secret", "password", "signature", "credential", "apikey", "api_key"
        };

        for (const auto& item : items) {
            QString decodedKey = QUrl::fromPercentEncoding(item.first.toUtf8()).toLower();
            bool isSensitive = false;

            if (exactSensitiveKeys.contains(decodedKey)) {
                isSensitive = true;
            } else if (decodedKey.startsWith("x-amz-") || decodedKey.startsWith("x-goog-")) {
                isSensitive = true;
            } else {
                for (const auto& pat : substringPatterns) {
                    if (decodedKey.contains(pat)) {
                        isSensitive = true;
                        break;
                    }
                }
            }

            if (isSensitive) {
                sanitizedQuery.addQueryItem(item.first, "***");
            } else {
                sanitizedQuery.addQueryItem(item.first, item.second);
            }
        }
        url.setQuery(sanitizedQuery);
    }

    return url.toString();
}

} // namespace Jonaki
