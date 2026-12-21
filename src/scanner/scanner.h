#pragma once
#include "document/document.h"
#include <atomic>
#include <functional>
#include <memory>

namespace dupleo {

using Cancel = std::shared_ptr<std::atomic_bool>;

struct Device {
    QString id;
    QString label;
};

struct Capabilities {
    QStringList sources;
    QStringList modes;
    QList<int> resolutions;
    QSizeF maximumMm;
    QString error;
};

struct ScanRequest {
    ScanOptions options;
    QString directory;
    QString side;
    int limit = 0;
    int mockSheets = 5;
    int mockOffset = 0;
    QStringList mockImages;
};

struct ScanResult {
    int count = 0;
    QString error;
    bool cancelled = false;
};

using PageReady = std::function<void(const Page &)>;

class ScannerBackend {
public:
    virtual ~ScannerBackend() = default;
    virtual ScanResult scan(const ScanRequest &request, const Cancel &cancel, const PageReady &ready) = 0;
};

class MockScanner final : public ScannerBackend {
public:
    ScanResult scan(const ScanRequest &request, const Cancel &cancel, const PageReady &ready) override;
};

class SaneScanner final : public ScannerBackend {
public:
    static QList<Device> discover(const QString &ip, const Cancel &cancel, QString *error);
    static Capabilities capabilities(const QString &device, const QString &source,
                                     const QString &mode, const Cancel &cancel);
    ScanResult scan(const ScanRequest &request, const Cancel &cancel, const PageReady &ready) override;
};
}
