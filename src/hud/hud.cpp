#include "hud.h"

#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlProperty>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

void LayoutTranslation::applyTo(QMatrix4x4* matrix) const{

    matrix->translate(offset.x(), offset.y());

}

void Instrument::setLayoutOffset(QPointF offset){

    if (!translation && offset.isNull()){

        return;

    }

    if (!translation){

        translation = new LayoutTranslation(this);
        translation->appendToItem(this);

    }
    translation->setOffset(offset);

}

QString HUDManager::parentName(Instrument* item) const{

    auto* parentInstrument = qobject_cast<Instrument*>(item->parentItem());
    return parentInstrument ? parentInstrument->name() : QString();

}

bool HUDManager::validName(const QString& name) const{

    return !name.isEmpty() && name != "." && name != ".." && !name.contains('/') && !name.contains('\\');

}

QList<Instrument*> HUDManager::siblingInstruments(QQuickItem* parent) const{

    QList<Instrument*> result;
    if (!parent){

        return result;

    }

    for (auto* child : parent->childItems()){

        if (auto* item = qobject_cast<Instrument*>(child)){

            result.append(item);

        }

    }

    std::stable_sort(result.begin(), result.end(), [](Instrument* first, Instrument* second){

        return first->z() < second->z();

    });
    std::reverse(result.begin(), result.end());
    return result;

}

bool HUDManager::collectInstruments(QQuickItem* current, QQuickItem* candidate, QMap<QString, QPointer<Instrument>>& found,
                         QString& reason){

    for (auto* child : current->childItems()){

        if (auto* instrument = qobject_cast<Instrument*>(child)){

            if (instrument->name().trimmed().isEmpty() || found.contains(instrument->name())){

                reason = QString("Empty or duplicate instrument name: %1").arg(instrument->name());
                return false;

            }

            if (current != candidate && !qobject_cast<Instrument*>(current)){

                reason = QString("Instrument '%1' must be a direct child of the HUD root or another Instrument.")
                             .arg(instrument->name());
                return false;

            }

            if (!std::isfinite(instrument->z())){

                reason = "Invalid instrument z value: " + instrument->name();
                return false;

            }
            found.insert(instrument->name(), instrument);

        }

        if (!collectInstruments(child, candidate, found, reason)){

            return false;

        }

    }

    return true;

}

QQuickItem* HUDManager::createHUD(const QString& path, QMap<QString, QPointer<Instrument>>& found, QString& reason){

    engine->clearComponentCache();
    QQmlComponent component(engine, QUrl::fromLocalFile(QDir(path).filePath("HUD.qml")));
    if (!component.isReady()){

        reason = component.errorString();
        if (reason.isEmpty()){

            reason = "HUD.qml is not ready";

        }

        return nullptr;

    }
    QObject* object = component.beginCreate(engine->rootContext());
    auto* candidate = qobject_cast<QQuickItem*>(object);
    if (candidate && host){

        candidate->setParent(host.data());
        candidate->setParentItem(host.data());
        candidate->setSize(host->size());

    }
    component.completeCreate();
    if (!candidate || component.isError()){

        reason = component.errorString();
        if (reason.isEmpty()){

            reason = "HUD root must be an Item.";

        }
        delete object;
        return nullptr;

    }

    if (qobject_cast<Instrument*>(candidate)){

        reason = "HUD root must be a container Item, not an Instrument.";
        delete candidate;
        return nullptr;

    }

    if (!collectInstruments(candidate, candidate, found, reason)){

        delete candidate;
        return nullptr;

    }

    return candidate;

}

bool HUDManager::copyTree(const QString& from, const QString& to){

    if (!QDir().mkpath(to)){

        return false;

    }

    const auto entries =
        QDir(from).entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries | QDir::Hidden | QDir::System);
    for (const auto& entry : entries){

        const QString destination = QDir(to).filePath(entry.fileName());

        if (entry.isSymLink()){

            return false;

        }

        if (entry.isDir()){

            if (!copyTree(entry.absoluteFilePath(), destination)){

                return false;

            }

        } else if (!entry.isFile() || !QFile::copy(entry.absoluteFilePath(), destination)){

            return false;

        }

    }

    return true;

}

QJsonObject HUDManager::readLayout(const QString& path, bool& invalid){

    invalid = false;
    QFile file(QDir(path).filePath("layout.json"));
    if (!file.exists()){

        return {};

    }

    if (!file.open(QIODevice::ReadOnly)){

        invalid = true;
        return {};

    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()){

        invalid = true;
        return {};

    }

    const auto object = document.object();
    for (auto entryIterator = object.constBegin(); entryIterator != object.constEnd(); ++entryIterator){

        if (!entryIterator.value().isObject()){

            invalid = true;
            return {};

        }

        const auto layoutEntry = entryIterator.value().toObject();
        for (const auto& key : {QString("offsetX"), QString("offsetY"), QString("z"), QString("rank")}){

            if (layoutEntry.contains(key) && (!layoutEntry.value(key).isDouble() || !std::isfinite(layoutEntry.value(key).toDouble()))){

                invalid = true;
                return {};

            }

        }

        if ((layoutEntry.contains("parent") && !layoutEntry.value("parent").isNull() && !layoutEntry.value("parent").isString()) ||
            (layoutEntry.contains("visible") && !layoutEntry.value("visible").isBool())){

            invalid = true;
            return {};

        }

    }

    return object;

}

QJsonObject HUDManager::reconcileLayout(QJsonObject data, const QMap<QString, QPointer<Instrument>>& found){

    QJsonObject result;
    for (auto entryIterator = found.constBegin(); entryIterator != found.constEnd(); ++entryIterator){

        auto* instrument = entryIterator.value().data();
        if (!instrument || !data.contains(entryIterator.key())){

            continue;

        }

        auto layoutEntry = data.value(entryIterator.key()).toObject();
        const QString parentInstrumentName = parentName(instrument);
        if (layoutEntry.value("parent").toString() != parentInstrumentName){

            layoutEntry.remove("offsetX");
            layoutEntry.remove("offsetY");
            layoutEntry.remove("z");
            layoutEntry.remove("rank");

        }
        layoutEntry["parent"] = parentInstrumentName.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(parentInstrumentName);
        result[entryIterator.key()] = layoutEntry;

    }

    return result;

}

void HUDManager::applyLayout(QQuickItem* candidate, const QMap<QString, QPointer<Instrument>>& found,
                       const QJsonObject& data){

    for (auto entryIterator = found.constBegin(); entryIterator != found.constEnd(); ++entryIterator){

        auto* instrument = entryIterator.value().data();
        const auto layoutEntry = data.value(entryIterator.key()).toObject();
        instrument->setLayoutOffset({layoutEntry.value("offsetX").toDouble(), layoutEntry.value("offsetY").toDouble()});
        if (layoutEntry.contains("z")){

            QQmlProperty(instrument, "z").write(layoutEntry.value("z").toDouble());

        }

        if (layoutEntry.contains("visible")){

            QQmlProperty(instrument, "visible").write(layoutEntry.value("visible").toBool());

        }

    }

    std::function<void(QQuickItem*)> order = [&](QQuickItem* parentItem){

        auto list = siblingInstruments(parentItem);
        std::stable_sort(list.begin(), list.end(), [&](Instrument* first, Instrument* second){

            if (first->z() != second->z()){

                return first->z() > second->z();

            }

            return data.value(first->name()).toObject().value("rank").toDouble(1e12) <
                   data.value(second->name()).toObject().value("rank").toDouble(1e12);

        });
        for (qsizetype index = list.size() - 1; index > 0; --index){

            auto* back = list[index];
            auto* front = list[index - 1];
            if (back->z() == front->z() && (data.value(back->name()).toObject().contains("rank") ||
                                            data.value(front->name()).toObject().contains("rank"))){

                front->stackAfter(back);

            }

        }

        for (auto* instrument : list){

            order(instrument);

        }

    };
    order(candidate);

}

bool HUDManager::saveLayout(const QString& name, const QJsonObject& data){

    QSaveFile file(QDir(projectPath(name)).filePath("layout.json"));
    const QByteArray bytes = QJsonDocument(data).toJson(QJsonDocument::Indented);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()){

        reportError("Could not save layout.json: " + file.errorString());
        return false;

    }

    return true;

}

void HUDManager::replaceHUD(QQuickItem* candidate, QMap<QString, QPointer<Instrument>> found){

    for (const auto& old : items){

        if (old){

            disconnect(old.data(), nullptr, this, nullptr);

        }

    }

    if (root){

        delete root.data();

    }
    root = candidate;
    items = std::move(found);
    for (const auto& instrumentPointer : items){

        if (instrumentPointer){

            connect(instrumentPointer.data(), &QQuickItem::visibleChanged, this, &HUDManager::instrumentsChanged);
            connect(instrumentPointer.data(), &QQuickItem::zChanged, this, &HUDManager::instrumentsChanged);

        }

    }
    emit instrumentsChanged();

}

QJsonObject HUDManager::instrumentLayout(Instrument* instrument) const{

    auto layoutEntry = overrides.value(instrument->name()).toObject();
    const auto parentInstrumentName = parentName(instrument);
    layoutEntry["parent"] = parentInstrumentName.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(parentInstrumentName);
    return layoutEntry;

}

QVariantList HUDManager::instruments() const{

    QVariantList result;
    std::function<void(QQuickItem*, int)> listInstruments = [&](QQuickItem* parentItem, int depth){

        auto list = siblingInstruments(parentItem);
        for (qsizetype index = 0; index < list.size(); ++index){

            auto* instrument = list[index];
            const bool children = !siblingInstruments(instrument).isEmpty();
            result.append(QVariantMap{{"name", instrument->name()},
                                      {"description", instrument->description()},
                                      {"depth", depth},
                                      {"shown", instrument->isVisible()},
                                      {"parentShown", parentItem->isVisible()},
                                      {"hasChildren", children},
                                      {"expanded", !collapsed.contains(instrument->name())},
                                      {"canUp", index > 0},
                                      {"canDown", index + 1 < list.size()}});
            if (!collapsed.contains(instrument->name())){

                listInstruments(instrument, depth + 1);

            }

        }

    };
    if (root){

        listInstruments(root, 0);

    }

    return result;

}

void HUDManager::initialize(QQmlEngine& qmlEngine, QQuickItem* container){

    engine = &qmlEngine;
    host = container;
    connect(container, &QQuickItem::widthChanged, this, [this]{

        if (root){

            root->setSize(host->size());

        }

    });
    connect(container, &QQuickItem::heightChanged, this, [this]{

        if (root){

            root->setSize(host->size());

        }

    });
    refresh();
    selectProject("Default");

}

void HUDManager::refresh(){

    QDir().mkpath(directory);
    names = QDir(directory).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name);
    if (names.removeOne("Default")){

        names.prepend("Default");

    }
    emit projectsChanged();

}

bool HUDManager::selectProject(const QString& name){

    if (!engine || !host || !validName(name) || !names.contains(name)){

        return false;

    }
    QMap<QString, QPointer<Instrument>> found;
    QString reason;
    auto* candidate = createHUD(projectPath(name), found, reason);
    if (!candidate){

        reportError(name + ": " + reason);
        return false;

    }

    bool invalid = false;
    const auto raw = readLayout(projectPath(name), invalid);
    const auto data = reconcileLayout(raw, found);
    applyLayout(candidate, found, data);
    project = name;
    overrides = data;
    damaged = invalid;
    collapsed.clear();
    replaceHUD(candidate, std::move(found));
    emit projectChanged();
    if (invalid){

        reportError("Invalid layout.json in " + name +
             ". Using QML defaults. Correct or remove layout.json and select the project again.");

    } else if (data != raw || !QFileInfo::exists(QDir(projectPath(name)).filePath("layout.json"))){

        saveLayout(name, data);

    }

    return true;

}

bool HUDManager::importProject(const QUrl& url){

    if (!url.isLocalFile()){

        return false;

    }
    QFileInfo source(url.toLocalFile());
    const QString name = source.fileName();
    if (!source.isDir() || !validName(name) || source.isSymLink()){

        reportError("Select a HUD project directory.");
        return false;

    }

    const QString destination = projectPath(name);
    if (QFileInfo::exists(destination)){

        reportError("A project named '" + name + "' already exists.");
        return false;

    }

    if (QDir(directory).canonicalPath().startsWith(source.canonicalFilePath() + "/") ||
        QDir(directory).canonicalPath() == source.canonicalFilePath()){

        reportError("Cannot import a directory containing the HUD project store.");
        return false;

    }
    QTemporaryDir stage(QDir(directory).filePath(".import-XXXXXX"));
    const QString staged = QDir(stage.path()).filePath(name);
    if (!stage.isValid() || !copyTree(source.absoluteFilePath(), staged) || !QDir().rename(staged, destination)){

        reportError("Could not copy the project (symlinks and special files are not supported).");
        return false;

    }
    refresh();
    if (!selectProject(name)){

        QDir(destination).removeRecursively();
        refresh();
        return false;

    }

    return true;

}

void HUDManager::toggleExpanded(const QString& name){

    if (collapsed.contains(name)){

        collapsed.remove(name);

    } else{

        collapsed.insert(name);

    }
    emit instrumentsChanged();

}

void HUDManager::toggleVisible(const QString& name){

    auto* instrument = items.value(name).data();
    if (!instrument || damaged || !instrument->parentItem()->isVisible()){

        return;

    }

    auto next = overrides;
    auto layoutEntry = instrumentLayout(instrument);
    const bool show = !instrument->isVisible();
    layoutEntry["visible"] = show;
    next[name] = layoutEntry;
    if (!saveLayout(project, next)){

        return;

    }
    overrides = next;
    QQmlProperty(instrument, "visible").write(show);
    emit instrumentsChanged();

}

void HUDManager::moveLayer(const QString& name, int direction){

    auto* instrument = items.value(name).data();
    if (!instrument || damaged || (direction != -1 && direction != 1)){

        return;

    }

    auto list = siblingInstruments(instrument->parentItem());
    const auto position = list.indexOf(instrument), target = position + direction;
    if (position < 0 || target < 0 || target >= list.size()){

        return;

    }
    QList<qreal> layerValues;
    for (auto* item : list){

        layerValues.append(item->z());

    }
    list.swapItemsAt(position, target);
    auto next = overrides;
    for (qsizetype index = 0; index < list.size(); ++index){

        auto layoutEntry = instrumentLayout(list[index]);
        layoutEntry["z"] = layerValues[index];
        layoutEntry["rank"] = int(index);
        next[list[index]->name()] = layoutEntry;

    }

    if (!saveLayout(project, next)){

        return;

    }
    overrides = next;
    for (qsizetype index = 0; index < list.size(); ++index){

        QQmlProperty(list[index], "z").write(layerValues[index]);

    }

    for (qsizetype index = list.size() - 1; index > 0; --index){

        if (list[index]->z() == list[index - 1]->z()){

            list[index - 1]->stackAfter(list[index]);

        }

    }
    emit instrumentsChanged();

}
