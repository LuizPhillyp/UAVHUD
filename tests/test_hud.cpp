#include "hud/hud.h"
#include "telemetry/telemetry.h"
#include <QGuiApplication>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <qqml.h>
#include <iostream>
#include <stdexcept>

int main(int argc, char* argv[]){

    QGuiApplication app(argc, argv);
    qmlRegisterType<Instrument>("UAVHUD", 1, 0, "Instrument");
    QTemporaryDir temporary;
    if (!temporary.isValid()){

        return 1;

    }

    const QString original = QDir::currentPath();
    if (!QDir::setCurrent(temporary.path())){

        return 1;

    }

    int result = 0;
    try{

        auto check = [](bool condition, const char* message){

            if (!condition){

                throw std::runtime_error(message);

            }

            std::cout << "PASS: " << message << '\n';

        };
        auto write = [](const QString& path, const QByteArray& data){

            if (!QDir().mkpath(QFileInfo(path).absolutePath())){

                throw std::runtime_error("mkdir failed");

            }
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size()){

                throw std::runtime_error("write failed");

            }

        };
        const QByteArray fixture = R"QML(import QtQuick
import UAVHUD 1.0
Item {
    Instrument { name: "Group"; x: 100; y: 100; width: 100; height: 80; rotation: 0
        Instrument { name: "Child"; x: 10; y: 10; width: 20; height: 20 }
    }
    Instrument { name: "Other"; x: 300; y: 100; width: 40; height: 40; z: 2 }
})QML";
        write("huds/Default/HUD.qml", fixture);
        write("huds/Invalid/HUD.qml", R"QML(import QtQuick
import UAVHUD 1.0
Item { Instrument { name: "Duplicate" } Instrument { name: "Duplicate" } })QML");
        write("huds/BadParent/HUD.qml", R"QML(import QtQuick
import UAVHUD 1.0
Item { Item { Instrument { name: "Bad" } } })QML");
        write("External/HUD.qml", fixture);
        write("huds/Default/layout.json", R"JSON({"Removed":{"offsetX":12}})JSON");
        Telemetry telemetry;
        HUDManager manager;
        QQmlEngine engine;
        QQuickItem host;
        host.setSize(QSizeF(600, 400));
        engine.rootContext()->setContextProperty("telemetry", &telemetry);
        manager.initialize(engine, &host);
        check(manager.selectedProject() == "Default", "default selected");
        check(manager.instruments().size() == 3, "nested instruments discovered");
        QFile json("huds/Default/layout.json");
        check(json.open(QIODevice::ReadOnly), "layout saved");
        check(QJsonDocument::fromJson(json.readAll()).object().isEmpty(), "removed instrument reconciled");
        json.close();
        check(!manager.selectProject("Invalid") && manager.selectedProject() == "Default",
              "duplicate rejected; active HUD preserved");
        check(!manager.selectProject("BadParent") && manager.selectedProject() == "Default", "invalid parent rejected");
        check(manager.importProject(QUrl::fromLocalFile(QDir::current().absoluteFilePath("External"))) &&
                  manager.selectedProject() == "External",
              "import selects copied project");
        check(!manager.importProject(QUrl::fromLocalFile(QDir::current().absoluteFilePath("External"))),
              "duplicate import rejected");
        check(manager.selectProject("Default"), "project switch");
        auto instrument = [&](const QString& name) -> Instrument*{

            for (auto* i : host.findChildren<Instrument*>()){

                if (i->name() == name){

                    return i;

                }

            }
            throw std::runtime_error("instrument missing");

        };
        manager.toggleVisible("Other");
        check(!instrument("Other")->isVisible(), "hide instrument");
        manager.toggleVisible("Other");
        check(instrument("Other")->isVisible(), "show instrument");
        manager.moveLayer("Group", -1);
        check(instrument("Group")->z() > instrument("Other")->z(), "sibling layer order");
        manager.toggleVisible("Other");
        check(manager.selectProject("External") && manager.selectProject("Default"), "switch away and back");
        check(!instrument("Other")->isVisible(), "persistent visibility");
        check(instrument("Group")->z() > instrument("Other")->z(), "persistent sibling layer order");
        std::cout << "HUD manager tests passed\n";

    } catch (const std::exception& e){

        std::cerr << "FAIL: " << e.what() << '\n';
        result = 1;

    }
    QDir::setCurrent(original);
    return result;

}
