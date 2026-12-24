// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings.h"
#include <KCModule>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QPushButton;
class QSpinBox;

namespace KWin
{

class WindTrailPreview;

class WindTrailConfig final : public KCModule
{
    Q_OBJECT

public:
    explicit WindTrailConfig(QObject *parent, const KPluginMetaData &data);
    void load() override;
    void save() override;
    void defaults() override;

private:
    using Settings = WindTrail::Settings;
    enum Preset { Crimson, White, Ice, Custom, Highlight };
    void chooseColor();
    void presetChanged(int index);
    void settingsChanged();
    Settings currentSettings() const;
    void applySettings(const Settings &settings);
    void updateColorButton();
    bool eventFilter(QObject *object, QEvent *event) override;

    QComboBox *m_preset;
    QPushButton *m_colorButton;
    QDoubleSpinBox *m_thickness;
    QDoubleSpinBox *m_intensity;
    QSpinBox *m_trailDuration;
    QSpinBox *m_activationSpeed;
    QSpinBox *m_smoothness;
    QCheckBox *m_disableInFullscreen;
    WindTrailPreview *m_preview;
    QColor m_color;
    Settings m_savedSettings;
    bool m_loading = false;
};

} // namespace KWin
