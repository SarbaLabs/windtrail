// SPDX-License-Identifier: GPL-3.0-or-later

#include "effect/effect.h"

#include <KCModule>
#include <KPluginFactory>

#include <QApplication>
#include <QComboBox>
#include <QJsonObject>
#include <QPluginLoader>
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
    QPluginLoader effect(app.arguments().at(1));
    if (effect.metaData().value(QStringLiteral("IID")).toString() != QLatin1StringView(EffectPluginFactory_iid)
        || !qobject_cast<KWin::EffectPluginFactory *>(effect.instance())) {
        qFatal("Cannot load the KWin effect factory: %s", qPrintable(effect.errorString()));
    }

    QPluginLoader settings(app.arguments().at(2));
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
    qInfo("Loaded both plugin factories and verified a settings round trip");
}
