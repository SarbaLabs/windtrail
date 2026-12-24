// SPDX-License-Identifier: GPL-3.0-or-later

#include "effect/effect.h"

#include <KCModule>
#include <KPluginFactory>

#include <QApplication>
#include <QComboBox>
#include <QJsonObject>
#include <QPluginLoader>
#include <QPushButton>
#include <QPalette>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>

#include <memory>

int main(int argc, char **argv)
{
    if (argc != 3) {
        qFatal("Expected the effect and configuration plugin paths");
    }
    QTemporaryDir configDir;
    if (!configDir.isValid()) {
        qFatal("Cannot create an isolated configuration directory");
    }
    qputenv("XDG_CONFIG_HOME", configDir.path().toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent");
    QApplication app(argc, argv);

    // Match KWin's native plugin ABI check without creating a compositor.
    QPluginLoader effect(QFileInfo(app.arguments().at(1)).absoluteFilePath());
    if (effect.metaData().value(QStringLiteral("IID")).toString() != QLatin1StringView(EffectPluginFactory_iid)
        || !qobject_cast<KWin::EffectPluginFactory *>(effect.instance())) {
        qFatal("Cannot load the KWin effect factory: %s", qPrintable(effect.errorString()));
    }

    QPluginLoader settings(QFileInfo(app.arguments().at(2)).absoluteFilePath());
    auto *factory = qobject_cast<KPluginFactory *>(settings.instance());
    if (!factory) {
        qFatal("Cannot load the settings factory: %s", qPrintable(settings.errorString()));
    }
    std::unique_ptr<KCModule> module(factory->create<KCModule>());
    if (!module) {
        qFatal("Failed to instantiate WindTrail settings");
    }
    auto *preset = module->widget()->findChild<QComboBox *>();
    if (!preset) {
        qFatal("Missing preset selector");
    }
    const auto language = qgetenv("LANGUAGE");
    const QString highlight = preset->itemText(4);
    if ((language == "fr" && highlight != QStringLiteral("Couleur de surbrillance du système"))
        || (language == "pt_BR" && highlight != QStringLiteral("Cor de destaque do sistema"))
        || (language == "en" && highlight != QStringLiteral("System highlight"))) {
        qFatal("Wrong translation: %s", qPrintable(highlight));
    }
    preset->setCurrentIndex(2);
    module->save();
    QSettings disk(configDir.filePath(QStringLiteral("kwinrc")), QSettings::IniFormat);
    if (!disk.contains(QStringLiteral("Effect-proxyx_windtrail/Color"))) {
        qFatal("Color was not saved to kwinrc");
    }
    module->defaults();
    module->load();
    if (preset->currentIndex() != 2) {
        qFatal("The saved preset did not reload");
    }
    auto *color = module->widget()->findChild<QPushButton *>();
    if (!color || color->text() != QStringLiteral("#43B8FF")) {
        qFatal("Failed to restore Ice Blue");
    }
    preset->setCurrentIndex(4);
    module->save();
    module->defaults();
    module->load();
    if (preset->currentIndex() != 4 || module->needsSave()) {
        qFatal("The saved highlight mode did not reload");
    }
    QPalette palette = app.palette();
    palette.setColor(QPalette::Highlight, QColor(12, 34, 56));
    app.setPalette(palette);
    app.processEvents();
    if (color->text() != QStringLiteral("#0C2238") || module->needsSave()) {
        qFatal("Changing palette should only update the preview: %s", qPrintable(color->text()));
    }
    preset->setCurrentIndex(3);
    if (color->text() != QStringLiteral("#43B8FF") || !module->needsSave()) {
        qFatal("Highlight overwrote the last fixed color");
    }
    module->defaults();
    if (!module->representsDefaults() || preset->currentIndex() != 0) {
        qFatal("Defaults were not restored");
    }
    qInfo("Loaded both plugins and verified %s, palette changes and persistence", qPrintable(highlight));
}
