#include "configuration.h"

#include <QHostAddress>
#include <QMetaObject>
#include <QRegularExpression>
#include <QUrl>
#include <iostream>
#include <utility>

void Configuration::rememberConnection(const QString& key, QVariantMap& saved, const QVariantMap& candidate){

    if (candidate.isEmpty() || saved == candidate){

        return;

    }
    saved = candidate;
    connectionSettings.setValue(key, saved);
    connectionSettings.sync();
    if (connectionSettings.status() != QSettings::NoError){

        std::cerr << "SETTINGS: could not save connection configuration\n";

    }

}

void Configuration::rememberTelemetry(TelemetryStatus status){

    if (status == TelemetryStatus::Waiting || status == TelemetryStatus::Receiving ||
        status == TelemetryStatus::Stalled){

        rememberConnection("connections/telemetry", savedTelemetry, pendingTelemetry);

    }

}

bool Configuration::requestTelemetry(std::function<void(TelemetryReceiver&)> operation){

    if (telemetryBusy){

        return false;

    }

    telemetryBusy = true;
    emit telemetryStatusChanged();
    auto* worker = &telemetryReceiver;
    const bool queued = QMetaObject::invokeMethod(
        worker,
        [this, worker, operation = std::move(operation)](){

            operation(*worker);
            QMetaObject::invokeMethod(
                this,
                [this](){

                    telemetryBusy = false;
                    telemetryStatus = telemetryReceiver.getData().status;
                    rememberTelemetry(telemetryStatus);
                    emit telemetryStatusChanged();
                },
                Qt::QueuedConnection);
        },
        Qt::QueuedConnection);

    if (!queued){

        telemetryBusy = false;
        emit telemetryStatusChanged();

    }

    return queued;

}

Configuration::Caps Configuration::ownCaps(GstCaps* caps){

    return Caps(caps, [](GstCaps* value){

        if (value){

            gst_caps_unref(value);

        }

    });

}

QStringList Configuration::labels(const std::vector<VideoOption>& options){

    QStringList result;
    for (const auto& option : options){

        result.append(option.label);

    }

    return result;

}

Configuration::Caps Configuration::formatCaps(const GstStructure* structure){

    const char* mediaType = gst_structure_get_name(structure);
    Caps caps = ownCaps(gst_caps_new_empty_simple(mediaType));

    if (gst_structure_has_name(structure, "video/x-raw")){

        const char* format = gst_structure_get_string(structure, "format");
        if (format){

            gst_caps_set_simple(caps.get(), "format", G_TYPE_STRING, format, nullptr);

        }

    }

    return caps;

}

QString Configuration::formatLabel(const GstStructure* structure){

    if (gst_structure_has_name(structure, "video/x-raw")){

        const char* format = gst_structure_get_string(structure, "format");
        if (format){

            return QString::fromUtf8(format);

        }

    }

    if (gst_structure_has_name(structure, "image/jpeg")){

        return "MJPEG";

    }

    if (gst_structure_has_name(structure, "video/x-h264")){

        return "H.264";

    }

    if (gst_structure_has_name(structure, "video/x-h265")){

        return "H.265";

    }

    return QString::fromUtf8(gst_structure_get_name(structure));

}

Configuration::Caps Configuration::resolutionCaps(const Caps& format, int width, int height){

    Caps caps = ownCaps(gst_caps_copy(format.get()));
    gst_caps_set_simple(caps.get(), "width", G_TYPE_INT, width, "height", G_TYPE_INT, height, nullptr);
    return caps;

}

Configuration::Caps Configuration::frameRateCaps(const Caps& resolution, int numerator, int denominator){

    Caps caps = ownCaps(gst_caps_copy(resolution.get()));
    gst_caps_set_simple(caps.get(), "framerate", GST_TYPE_FRACTION, numerator, denominator, nullptr);
    return caps;

}

int Configuration::addOption(std::vector<VideoOption>& options, const QString& label, const Caps& caps){

    for (std::size_t index = 0; index < options.size(); ++index){

        if (gst_caps_is_equal(options[index].caps.get(), caps.get())){

            return static_cast<int>(index);

        }

    }

    options.push_back({label, caps});
    return static_cast<int>(options.size() - 1);

}

QString Configuration::resolutionLabel(int width, int height){

    return QString::number(width) + " x " + QString::number(height);

}

QString Configuration::frameRateLabel(int numerator, int denominator){

    if (denominator == 1){

        return QString::number(numerator) + " FPS";

    }

    return QString::number(numerator) + "/" + QString::number(denominator) + " FPS";

}

std::vector<int> Configuration::integerChoices(const GValue* value){

    if (!value){

        return {};

    }

    if (G_VALUE_HOLDS_INT(value)){

        return {g_value_get_int(value)};

    }

    if (GST_VALUE_HOLDS_INT_RANGE(value)){

        return {gst_value_get_int_range_min(value), gst_value_get_int_range_max(value)};

    }

    return {};

}

std::vector<std::pair<int, int>> Configuration::fractionChoices(const GValue* value){

    if (!value){

        return {};

    }

    if (GST_VALUE_HOLDS_FRACTION(value)){

        return {{gst_value_get_fraction_numerator(value), gst_value_get_fraction_denominator(value)}};

    }

    if (GST_VALUE_HOLDS_FRACTION_RANGE(value)){

        const GValue* minimum = gst_value_get_fraction_range_min(value);
        const GValue* maximum = gst_value_get_fraction_range_max(value);
        return {{gst_value_get_fraction_numerator(minimum), gst_value_get_fraction_denominator(minimum)},
                {gst_value_get_fraction_numerator(maximum), gst_value_get_fraction_denominator(maximum)}};

    }

    return {};

}

bool Configuration::hasSelectedDevice() const{

    return selectedVideoDevice >= 0 && selectedVideoDevice < static_cast<int>(devices.size());

}

void Configuration::clearVideoModes(){

    negotiatedCaps.reset();
    negotiatedDecodedCaps.reset();
    formats.clear();
    resolutions.clear();
    frameRates.clear();
    selectedVideoFormat = -1;
    selectedVideoResolution = -1;
    selectedVideoFrameRate = -1;

}

void Configuration::updateNetworkVideoModes(){

    Caps encoded = ownCaps(receiver.getStreamInfo());
    Caps decoded = ownCaps(receiver.getDecodedStreamInfo());

    if (!encoded || !decoded || !gst_caps_is_fixed(encoded.get()) || !gst_caps_is_fixed(decoded.get())){

        if (negotiatedCaps || negotiatedDecodedCaps){

            clearVideoModes();
            emit videoModesChanged();

        }

        return;

    }

    if (negotiatedCaps && negotiatedDecodedCaps && gst_caps_is_equal(negotiatedCaps.get(), encoded.get()) &&
        gst_caps_is_equal(negotiatedDecodedCaps.get(), decoded.get())){

        return;

    }

    clearVideoModes();
    negotiatedCaps = encoded;
    negotiatedDecodedCaps = decoded;

    const GstStructure* rtp = gst_caps_get_structure(encoded.get(), 0);
    const GstStructure* raw = gst_caps_get_structure(decoded.get(), 0);
    const char* encoding = gst_structure_get_string(rtp, "encoding-name");
    QString label = encoding ? QString::fromUtf8(encoding) : "Unspecified";
    if (label == "H264"){

        label = "H.264";

    }

    if (label == "H265"){

        label = "H.265";

    }
    selectedVideoFormat = addOption(formats, label, encoded);

    int width = 0, height = 0;
    if (gst_structure_get_int(raw, "width", &width) && gst_structure_get_int(raw, "height", &height) && width > 0 &&
        height > 0){

        selectedVideoResolution = addOption(resolutions, resolutionLabel(width, height), decoded);

    }

    int numerator = 0, denominator = 0;
    QString rate = "Unspecified";
    if (gst_structure_get_fraction(raw, "framerate", &numerator, &denominator) && numerator > 0 && denominator > 0){

        rate = frameRateLabel(numerator, denominator);

    }
    selectedVideoFrameRate = addOption(frameRates, rate, decoded);

    emit videoModesChanged();

}

void Configuration::updateVideoModes(){

    if (networkVideoSelected && videoStatus == ReceiverStatus::Receiving){

        updateNetworkVideoModes();
        return;

    }
    Caps current =
        ownCaps(videoStatus == ReceiverStatus::Receiving && hasSelectedDevice() ? receiver.getStreamInfo() : nullptr);

    if (!current || !gst_caps_is_fixed(current.get())){

        if (negotiatedCaps || negotiatedDecodedCaps){

            clearVideoModes();
            emit videoModesChanged();

        }

        return;

    }

    if (negotiatedCaps && gst_caps_is_equal(negotiatedCaps.get(), current.get())){

        return;

    }

    clearVideoModes();
    negotiatedCaps = current;
    if (hasSelectedDevice() && negotiatedCaps){

        const QString name = QString::fromStdString(devices[selectedVideoDevice].name);
        if (getVideoDevices().count(name) == 1){

            const GstStructure* actual = gst_caps_get_structure(negotiatedCaps.get(), 0);

            Caps mode = formatCaps(actual);
            GstStructure* destination = gst_caps_get_structure(mode.get(), 0);
            for (const char* field : {"width", "height", "framerate"}){

                if (const GValue* value = gst_structure_get_value(actual, field)){

                    gst_structure_set_value(destination, field, value);

                }

            }
            gchar* text = gst_caps_to_string(mode.get());
            const QVariantMap candidate{{"type", "local"}, {"device", name}, {"caps", QString::fromUtf8(text)}};
            g_free(text);
            rememberConnection("connections/video", savedVideo, candidate);

        }

    }

    Caps supported = ownCaps(receiver.getSupportedCapabilities(devices[selectedVideoDevice]));

    GstCaps* modeCaps = gst_caps_new_empty();
    for (guint index = 0; index < gst_caps_get_size(supported.get()); ++index){

        const GstStructure* source = gst_caps_get_structure(supported.get(), index);
        GstStructure* mode = gst_structure_new_empty(gst_structure_get_name(source));
        for (const char* field : {"format", "width", "height", "framerate"}){

            if (const GValue* value = gst_structure_get_value(source, field)){

                gst_structure_set_value(mode, field, value);

            }

        }
        gst_caps_append_structure(modeCaps, mode);

    }
    Caps normalized = ownCaps(gst_caps_normalize(modeCaps));
    const GstStructure* actual = gst_caps_get_structure(current.get(), 0);
    Caps actualFormat = formatCaps(actual);

    for (guint index = 0; index < gst_caps_get_size(normalized.get()); ++index){

        const GstStructure* structure = gst_caps_get_structure(normalized.get(), index);
        addOption(formats, formatLabel(structure), formatCaps(structure));

    }

    selectedVideoFormat = addOption(formats, formatLabel(actual), actualFormat);

    Caps compatible = ownCaps(gst_caps_intersect(normalized.get(), actualFormat.get()));
    for (guint index = 0; index < gst_caps_get_size(compatible.get()); ++index){

        const GstStructure* structure = gst_caps_get_structure(compatible.get(), index);
        auto widths = integerChoices(gst_structure_get_value(structure, "width"));
        auto heights = integerChoices(gst_structure_get_value(structure, "height"));

        for (int width : widths){

            for (int height : heights){

                if (width > 0 && height > 0){

                    Caps choice = resolutionCaps(actualFormat, width, height);
                    if (gst_caps_can_intersect(supported.get(), choice.get())){

                        addOption(resolutions, resolutionLabel(width, height), choice);

                    }

                }

            }

        }

    }

    int width = 0;
    int height = 0;
    if (gst_structure_get_int(actual, "width", &width) && gst_structure_get_int(actual, "height", &height) &&
        width > 0 && height > 0){

        Caps actualResolution = resolutionCaps(actualFormat, width, height);
        selectedVideoResolution = addOption(resolutions, resolutionLabel(width, height), actualResolution);

        compatible = ownCaps(gst_caps_intersect(normalized.get(), actualResolution.get()));
        for (guint index = 0; index < gst_caps_get_size(compatible.get()); ++index){

            const GstStructure* structure = gst_caps_get_structure(compatible.get(), index);
            for (auto [numerator, denominator] : fractionChoices(gst_structure_get_value(structure, "framerate"))){

                if (numerator > 0 && denominator > 0){

                    Caps choice = frameRateCaps(actualResolution, numerator, denominator);
                    if (gst_caps_can_intersect(supported.get(), choice.get())){

                        addOption(frameRates, frameRateLabel(numerator, denominator), choice);

                    }

                }

            }

        }

        int numerator = 0;
        int denominator = 0;
        if (gst_structure_get_fraction(actual, "framerate", &numerator, &denominator) && numerator > 0 &&
            denominator > 0){

            selectedVideoFrameRate = addOption(frameRates, frameRateLabel(numerator, denominator),
                                               frameRateCaps(actualResolution, numerator, denominator));

        }

    }

    emit videoModesChanged();

}

void Configuration::selectVideoMode(const std::vector<VideoOption>& options, int index, int selected){

    if (networkVideoSelected || videoStatus != ReceiverStatus::Receiving || !hasSelectedDevice() || index < 0 ||
        index >= static_cast<int>(options.size()) || index == selected){

        return;

    }

    receiver.start(devices[selectedVideoDevice], options[index].caps.get());
    update();

}

Configuration::Configuration(VideoReceiver& receiver, TelemetryReceiver& telemetryReceiver)
    : receiver(receiver), telemetryReceiver(telemetryReceiver){
}

void Configuration::restoreLocalVideoSelection(){

    if (savedVideo.value("type").toString() != "local"){

        return;

    }

    const QString name = savedVideo.value("device").toString();
    const QStringList names = getVideoDevices();
    if (!name.isEmpty() && names.count(name) == 1 && names.indexOf(name) < static_cast<int>(devices.size())){

        selectedVideoDevice = names.indexOf(name);
        emit selectedVideoDeviceChanged();

    }

}

void Configuration::connectSavedSources(){

    if (connectionSettings.value("connections/reconnectTelemetry", false).toBool()){

        const QString telemetryType = savedTelemetry.value("type").toString();
        if (telemetryType == "UDP"){

            connectTelemetryUDP(savedTelemetry.value("port").toInt());

        } else if (telemetryType == "TCP"){

            connectTelemetryTCP(savedTelemetry.value("address").toString(), savedTelemetry.value("port").toInt());

        } else if (telemetryType == "Serial"){

            connectTelemetrySerial(savedTelemetry.value("device").toString(), savedTelemetry.value("baud").toInt());

        }

    }

    if (connectionSettings.value("connections/reconnectVideo", false).toBool()){

        const QString videoType = savedVideo.value("type").toString();
        if (videoType == "rtsp"){

            connectRTSP(savedVideo.value("url").toString());

        } else if (videoType == "local"){

            if (hasSelectedDevice()){

                selectVideoDevice(selectedVideoDevice);

            } else{

                std::cerr << "VIDEO: saved camera unavailable or ambiguous; select a source manually\n";

            }

        }

    }

}

void Configuration::saveConnectionState(){

    const bool videoReceiving = update() == ReceiverStatus::Receiving;
    bool reconnectVideo = false;

    if (videoReceiving && networkVideoSelected){

        reconnectVideo = savedVideo.value("type").toString() == "rtsp" && pendingRTSPUrl.isEmpty();

    } else if (videoReceiving && hasSelectedDevice()){

        const QString name = QString::fromStdString(devices[selectedVideoDevice].name);
        reconnectVideo = savedVideo.value("type").toString() == "local" &&
                         savedVideo.value("device").toString() == name && getVideoDevices().count(name) == 1;

    }

    TelemetryStatus status = TelemetryStatus::Inactive;
    QMetaObject::invokeMethod(&telemetryReceiver, [this, &status]{

        status = telemetryReceiver.getData().status;

    }, Qt::BlockingQueuedConnection);

    rememberTelemetry(status);

    const bool telemetryConnected = status == TelemetryStatus::Waiting || status == TelemetryStatus::Receiving ||
                                    status == TelemetryStatus::Stalled;
    const bool reconnectTelemetry = telemetryConnected && !pendingTelemetry.isEmpty() &&
                                    pendingTelemetry == savedTelemetry;

    connectionSettings.setValue("connections/reconnectVideo", reconnectVideo);
    connectionSettings.setValue("connections/reconnectTelemetry", reconnectTelemetry);
    connectionSettings.sync();

    if (connectionSettings.status() != QSettings::NoError){

        std::cerr << "SETTINGS: could not save connection state\n";

    }

}

QString Configuration::getTelemetryStatus() const{

    if (telemetryBusy){

        return "Applying";

    }
    switch (telemetryStatus){

    case TelemetryStatus::Inactive:
        return "Inactive";
    case TelemetryStatus::Connecting:
        return "Connecting";
    case TelemetryStatus::Waiting:
        return "Waiting for telemetry";
    case TelemetryStatus::Receiving:
        return "Active";
    case TelemetryStatus::Stalled:
        return "Stalled";
    case TelemetryStatus::Disconnected:
        return "Disconnected";
    case TelemetryStatus::Error:
        return "Error";

    }

    return "Unknown";

}

bool Configuration::isTelemetryRunning() const{

    return telemetryStatus == TelemetryStatus::Connecting || telemetryStatus == TelemetryStatus::Waiting ||
           telemetryStatus == TelemetryStatus::Receiving || telemetryStatus == TelemetryStatus::Stalled;

}

bool Configuration::connectTelemetryUDP(int port){

    if (port < 1 || port > 65535){

        return false;

    }

    const bool queued = requestTelemetry([port](TelemetryReceiver& worker){

        worker.startUDP(static_cast<quint16>(port));

    });
    if (queued){

        pendingTelemetry = {{"type", "UDP"}, {"port", port}};

    }

    return queued;

}

bool Configuration::connectTelemetryTCP(const QString& address, int port){

    QHostAddress host;
    if (port < 1 || port > 65535 || !host.setAddress(address) || host.protocol() != QAbstractSocket::IPv4Protocol ||
        address != host.toString()){

        return false;

    }

    const bool queued = requestTelemetry([address, port](TelemetryReceiver& worker){

        worker.startTCP(address, static_cast<quint16>(port));

    });
    if (queued){

        pendingTelemetry = {{"type", "TCP"}, {"address", address}, {"port", port}};

    }

    return queued;

}

bool Configuration::connectTelemetrySerial(const QString& device, int baudRate){

    const QString name = device.trimmed();
    if (name.isEmpty() || baudRate < 1){

        return false;

    }

    const bool queued = requestTelemetry([name, baudRate](TelemetryReceiver& worker){

        worker.startSerial(name, baudRate);

    });
    if (queued){

        pendingTelemetry = {{"type", "Serial"}, {"device", name}, {"baud", baudRate}};

    }

    return queued;

}

void Configuration::disconnectTelemetry(){

    if (requestTelemetry([](TelemetryReceiver& worker){

            worker.stop();
        })){

        pendingTelemetry.clear();
        connectionSettings.setValue("connections/reconnectTelemetry", false);
        connectionSettings.sync();

    }

}

void Configuration::updateTelemetry(const TelemetryData& snapshot){

    if (!telemetryBusy && telemetryStatus != snapshot.status){

        telemetryStatus = snapshot.status;
        rememberTelemetry(telemetryStatus);
        emit telemetryStatusChanged();

    }

}

QStringList Configuration::getVideoDevices() const{

    QStringList names;

    for (const auto& device : devices){

        names.append(QString::fromStdString(device.name));

    }

    names.append("None");

    return names;

}

int Configuration::getSelectedVideoDevice() const{

    return selectedVideoDevice;

}

bool Configuration::isNetworkVideoSelected() const{

    return networkVideoSelected;

}

QString Configuration::makeRTSPUrl(const QString& address, const QString& port, const QString& stream) const{

    const QStringList octets = address.split('.');
    if (octets.size() != 4){

        return {};

    }

    static const QRegularExpression digits("^[0-9]{1,3}$");
    QStringList canonical;
    for (const QString& octet : octets){

        if (!digits.match(octet).hasMatch() || octet.toInt() > 255){

            return {};

        }
        canonical.append(QString::number(octet.toInt()));

    }

    QUrl url;
    url.setScheme("rtsp");
    url.setHost(canonical.join('.'));

    if (!port.isEmpty()){

        static const QRegularExpression portDigits("^[0-9]{1,5}$");
        if (!portDigits.match(port).hasMatch() || port.toInt() < 1 || port.toInt() > 65535){

            return {};

        }
        url.setPort(port.toInt());

    }

    if (!stream.isEmpty()){

        const QString path = stream.startsWith('/') ? stream : "/" + stream;

        url.setPath(path, QUrl::TolerantMode);

    }

    return url.isValid() ? url.toString(QUrl::FullyEncoded) : QString{};

}

QVariantMap Configuration::parseRTSPUrl(const QString& text) const{

    static const QRegularExpression syntax(R"(^rtsp://([0-9]{1,3}(?:\.[0-9]{1,3}){3})(?::([0-9]{1,5}))?(/[^?#]*)?$)",
                                           QRegularExpression::CaseInsensitiveOption);
    const auto match = syntax.match(text);
    if (!match.hasMatch()){

        return {{"valid", false}};

    }

    const QUrl parsed(text, QUrl::StrictMode);
    if (!parsed.isValid()){

        return {{"valid", false}};

    }

    const QString address = match.captured(1);
    const QString port = match.captured(2);
    const QString path = parsed.path(QUrl::FullyEncoded);

    const QString stream = path.size() > 1 && !path.startsWith("//") ? path.mid(1) : path;
    const QString url = makeRTSPUrl(address, port, stream);
    if (url.isEmpty()){

        return {{"valid", false}};

    }

    const QUrl canonical(url);
    return {{"valid", true},
            {"address", canonical.host()},
            {"port", port.isEmpty() ? QString{} : QString::number(canonical.port())},
            {"stream", stream},
            {"url", url}};

}

bool Configuration::connectRTSP(const QString& text){

    const QVariantMap endpoint = parseRTSPUrl(text);
    if (!endpoint.value("valid").toBool()){

        return false;

    }

    selectedVideoDevice = -1;
    networkVideoSelected = true;
    emit selectedVideoDeviceChanged();

    pendingRTSPUrl = endpoint.value("url").toString();
    const bool started = receiver.startRTSP(pendingRTSPUrl.toStdString());
    update();
    return started;

}

void Configuration::disconnectVideo(){

    selectVideoDevice(-1);

}

QString Configuration::getVideoStatus() const{

    switch (videoStatus){

    case ReceiverStatus::Inactive:
        return "Inactive";

    case ReceiverStatus::Stopped:
        return "Stopped";

    case ReceiverStatus::Starting:
        return "Connecting";

    case ReceiverStatus::Receiving:
        return "Active";

    case ReceiverStatus::Error:
        return "Error";

    }

    return "Unknown";

}

void Configuration::selectVideoFormat(int index){

    selectVideoMode(formats, index, selectedVideoFormat);

}

void Configuration::selectVideoResolution(int index){

    selectVideoMode(resolutions, index, selectedVideoResolution);

}

void Configuration::selectVideoFrameRate(int index){

    selectVideoMode(frameRates, index, selectedVideoFrameRate);

}

void Configuration::refreshVideoDevices(){

    QStringList previousNames = getVideoDevices();

    QString selectedName = previousNames.value(selectedVideoDevice);

    devices = receiver.discoverDevices();

    QStringList names = getVideoDevices();

    if (names == previousNames){

        return;

    }

    selectedVideoDevice = -1;

    if (!selectedName.isEmpty() && names.count(selectedName) == 1 && previousNames.count(selectedName) == 1){

        selectedVideoDevice = names.indexOf(selectedName);

    }

    emit videoDevicesChanged();
    emit selectedVideoDeviceChanged();

}

void Configuration::selectVideoDevice(int index){

    if (index == -1){

        receiver.deactivate();
        pendingRTSPUrl.clear();
        connectionSettings.setValue("connections/reconnectVideo", false);
        connectionSettings.sync();

        selectedVideoDevice = -1;
        networkVideoSelected = false;

        emit selectedVideoDeviceChanged();

        update();

        return;

    }

    if (index < 0 || index >= static_cast<int>(devices.size())){

        return;

    }

    selectedVideoDevice = index;
    networkVideoSelected = false;

    emit selectedVideoDeviceChanged();

    pendingRTSPUrl.clear();
    Caps requested;
    const QString name = QString::fromStdString(devices[index].name);
    if (savedVideo.value("type").toString() == "local" && savedVideo.value("device").toString() == name &&
        getVideoDevices().count(name) == 1){

        const QByteArray text = savedVideo.value("caps").toString().toUtf8();
        if (!text.isEmpty()){

            requested = ownCaps(gst_caps_from_string(text.constData()));

        }

    }
    receiver.start(devices[index], requested.get());

    update();

}

ReceiverStatus Configuration::update(){

    ReceiverStatus currentStatus = receiver.getStatus();

    if (videoStatus != currentStatus){

        videoStatus = currentStatus;

        emit videoStatusChanged();

    }

    updateVideoModes();

    if (videoStatus == ReceiverStatus::Receiving && networkVideoSelected && !pendingRTSPUrl.isEmpty()){

        rememberConnection("connections/video", savedVideo, {{"type", "rtsp"}, {"url", pendingRTSPUrl}});
        pendingRTSPUrl.clear();

    }

    return videoStatus;

}
