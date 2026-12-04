#include <common/mavlink.h>
#include "telemetry.h"

#include <QThread>
#include <QNetworkDatagram>
#include <QHostAddress>
#include <iostream>

void TelemetryReceiver::setStatus(TelemetryStatus status){

    std::lock_guard lock(mutex);
    data.status = status;
    if (status != TelemetryStatus::Waiting){

        lastMessageTime.reset();

    }

}

void TelemetryReceiver::processMessage(const mavlink_message_t& message){

    switch (message.msgid){

    case MAVLINK_MSG_ID_ATTITUDE:{

        mavlink_attitude_t attitude{};
        mavlink_msg_attitude_decode(&message, &attitude);

        data.pitchRad = attitude.pitch;
        data.rollRad = attitude.roll;
        lastMessageTime = std::chrono::steady_clock::now();
        break;

    }

    case MAVLINK_MSG_ID_VFR_HUD:{

        mavlink_vfr_hud_t vfr{};
        mavlink_msg_vfr_hud_decode(&message, &vfr);

        data.airspeedMps = vfr.airspeed;
        data.headingDeg = vfr.heading;
        data.altitudeMslM = vfr.alt;
        data.verticalSpeedMps = vfr.climb;
        lastMessageTime = std::chrono::steady_clock::now();
        break;

    }

    case MAVLINK_MSG_ID_ALTITUDE:{

        mavlink_altitude_t altitude{};
        mavlink_msg_altitude_decode(&message, &altitude);

        data.altitudeAglM = altitude.altitude_terrain < -1000.0f ? NAN : altitude.altitude_terrain;
        lastMessageTime = std::chrono::steady_clock::now();
        break;

    }

    default:
        break;

    }

}

void TelemetryReceiver::processBytes(const QByteArray& bytes){

    mavlink_message_t message{};
    mavlink_status_t status{};
    for (unsigned char byte : bytes){

        if (mavlink_frame_char_buffer(&parserBuffer, &parserStatus, byte, &message, &status) == MAVLINK_FRAMING_OK){

            std::lock_guard lock(mutex);
            processMessage(message);

        }

    }

}

bool TelemetryReceiver::startUDP(quint16 port){

    Q_ASSERT(QThread::currentThread() == thread());
    stop();

    udpSocket = new QUdpSocket(this);

    if (!udpSocket->bind(QHostAddress::AnyIPv4, port, QAbstractSocket::DontShareAddress)){

        std::cerr << "FAILED TO OPEN TELEMETRY UDP PORT " << port << ": " << udpSocket->errorString().toStdString()
                  << '\n';
        delete udpSocket;
        udpSocket = nullptr;
        setStatus(TelemetryStatus::Error);
        return false;

    }

    setStatus(TelemetryStatus::Waiting);
    connect(udpSocket, &QUdpSocket::readyRead, this, [this](){

        while (udpSocket->hasPendingDatagrams()){

            QNetworkDatagram datagram = udpSocket->receiveDatagram();
            if (datagram.isValid()){

                processBytes(datagram.data());

            }

        }

    });

    std::cout << "TELEMETRY: Listening on UDP port " << port << std::endl;
    return true;

}

bool TelemetryReceiver::startTCP(const QString& host, quint16 port){

    Q_ASSERT(QThread::currentThread() == thread());
    stop();

    tcpSocket = new QTcpSocket(this);
    setStatus(TelemetryStatus::Connecting);

    connect(tcpSocket, &QTcpSocket::readyRead, this, [this](){

        processBytes(tcpSocket->readAll());

    });

    connect(tcpSocket, &QTcpSocket::connected, this, [this](){

        setStatus(TelemetryStatus::Waiting);
        std::cout << "TELEMETRY: TCP connected to " << tcpSocket->peerName().toStdString() << ':'
                  << tcpSocket->peerPort() << std::endl;

    });

    connect(tcpSocket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error){

        if (error != QAbstractSocket::RemoteHostClosedError){

            std::cerr << "TELEMETRY TCP ERROR: " << tcpSocket->errorString().toStdString() << '\n';
            setStatus(TelemetryStatus::Error);

        }

    });

    connect(tcpSocket, &QTcpSocket::disconnected, this, [this](){

        processBytes(tcpSocket->readAll());

        parserBuffer = {};
        parserStatus = {};
{

            std::lock_guard lock(mutex);
            lastMessageTime.reset();
            if (data.status != TelemetryStatus::Error){

                data.status = TelemetryStatus::Disconnected;

            }

        }

        std::cout << "TELEMETRY: TCP disconnected" << std::endl;

    });

    std::cout << "TELEMETRY: Connecting to " << host.toStdString() << ':' << port << std::endl;
    tcpSocket->connectToHost(host, port);
    return true;

}

bool TelemetryReceiver::startSerial(const QString& device, qint32 baudRate){

    Q_ASSERT(QThread::currentThread() == thread());
    stop();

    serialPort = new QSerialPort(this);
    serialPort->setPortName(device);

    if (!serialPort->setBaudRate(baudRate) || !serialPort->setDataBits(QSerialPort::Data8) ||
        !serialPort->setParity(QSerialPort::NoParity) || !serialPort->setStopBits(QSerialPort::OneStop) ||
        !serialPort->setFlowControl(QSerialPort::NoFlowControl) || !serialPort->open(QIODevice::ReadOnly)){

        std::cerr << "FAILED TO OPEN TELEMETRY SERIAL PORT " << device.toStdString() << ": "
                  << serialPort->errorString().toStdString() << '\n';
        delete serialPort;
        serialPort = nullptr;
        setStatus(TelemetryStatus::Error);
        return false;

    }

    setStatus(TelemetryStatus::Waiting);
    connect(serialPort, &QSerialPort::readyRead, this, [this](){

        processBytes(serialPort->readAll());

    });

    connect(serialPort, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error){

        if (error == QSerialPort::NoError){

            return;

        }

        std::cerr << "TELEMETRY SERIAL ERROR: " << serialPort->errorString().toStdString() << '\n';

        if (error == QSerialPort::ResourceError || error == QSerialPort::DeviceNotFoundError ||
            error == QSerialPort::ReadError){

            if (serialPort->isOpen()){

                const bool previouslyBlocked = serialPort->blockSignals(true);
                serialPort->close();
                serialPort->blockSignals(previouslyBlocked);

            }

            parserBuffer = {};
            parserStatus = {};
            setStatus(TelemetryStatus::Error);

        }

    });

    processBytes(serialPort->readAll());
    std::cout << "TELEMETRY: Serial port " << device.toStdString() << " at " << baudRate << " baud" << std::endl;
    return true;

}

void TelemetryReceiver::stop(){

    Q_ASSERT(QThread::currentThread() == thread());

    if (udpSocket){

        udpSocket->disconnect(this);

    }

    if (tcpSocket){

        tcpSocket->disconnect(this);

    }

    if (serialPort){

        serialPort->disconnect(this);

    }

    delete udpSocket;
    delete tcpSocket;
    delete serialPort;
    udpSocket = nullptr;
    tcpSocket = nullptr;
    serialPort = nullptr;

    parserBuffer = {};
    parserStatus = {};

    std::lock_guard lock(mutex);
    data = TelemetryData{};
    lastMessageTime.reset();

}

TelemetryData TelemetryReceiver::getData() const{

    std::lock_guard lock(mutex);
    TelemetryData snapshot = data;

    if (snapshot.status == TelemetryStatus::Waiting && lastMessageTime){

        snapshot.linkConnected = std::chrono::steady_clock::now() - *lastMessageTime < std::chrono::seconds(3);
        snapshot.status = snapshot.linkConnected ? TelemetryStatus::Receiving : TelemetryStatus::Stalled;

    }

    return snapshot;

}

bool Telemetry::changed(float previous, float current){

    return previous != current && !(std::isnan(previous) && std::isnan(current));

}

void Telemetry::update(const TelemetryData& snapshot){

    const bool pitchRadUpdated = changed(data.pitchRad, snapshot.pitchRad);
    const bool rollRadUpdated = changed(data.rollRad, snapshot.rollRad);
    const bool airspeedMpsUpdated = changed(data.airspeedMps, snapshot.airspeedMps);
    const bool headingDegUpdated = changed(data.headingDeg, snapshot.headingDeg);
    const bool altitudeMslMUpdated = changed(data.altitudeMslM, snapshot.altitudeMslM);
    const bool verticalSpeedMpsUpdated = changed(data.verticalSpeedMps, snapshot.verticalSpeedMps);
    const bool altitudeAglMUpdated = changed(data.altitudeAglM, snapshot.altitudeAglM);
    const bool linkConnectedUpdated = data.linkConnected != snapshot.linkConnected;

    data = snapshot;

    if (pitchRadUpdated){

        emit pitchRadChanged();

    }

    if (rollRadUpdated){

        emit rollRadChanged();

    }

    if (airspeedMpsUpdated){

        emit airspeedMpsChanged();

    }

    if (headingDegUpdated){

        emit headingDegChanged();

    }

    if (altitudeMslMUpdated){

        emit altitudeMslMChanged();

    }

    if (verticalSpeedMpsUpdated){

        emit verticalSpeedMpsChanged();

    }

    if (altitudeAglMUpdated){

        emit altitudeAglMChanged();

    }

    if (linkConnectedUpdated){

        emit linkConnectedChanged();

    }

    if (pitchRadUpdated || rollRadUpdated || airspeedMpsUpdated || headingDegUpdated || altitudeMslMUpdated ||
        verticalSpeedMpsUpdated || altitudeAglMUpdated || linkConnectedUpdated){

        emit updated();

    }

}
