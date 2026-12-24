/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "windtrail_config.h"
#include "trail.h"

#include <KLocalizedString>

#include <KConfigGroup>
#include <KPluginFactory>
#include <KSharedConfig>
#include <kconfig_version.h>

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QEvent>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

K_PLUGIN_CLASS(KWin::WindTrailConfig)

namespace KWin
{

namespace
{

QString colorStyle(const QColor &color)
{
    const qreal luminance = 0.2126 * color.redF()
        + 0.7152 * color.greenF()
        + 0.0722 * color.blueF();

    const QString textColor = luminance > 0.58
        ? QStringLiteral("#151515")
        : QStringLiteral("#ffffff");

    return QStringLiteral(
        "QPushButton {"
        "  background-color: %1;"
        "  color: %2;"
        "  border: 1px solid rgba(127,127,127,0.7);"
        "  border-radius: 6px;"
        "  padding: 6px 12px;"
        "}")
        .arg(color.name(QColor::HexRgb), textColor);
}

} // namespace

class WindTrailPreview final : public QFrame
{
public:
    explicit WindTrailPreview(QWidget *parent = nullptr)
        : QFrame(parent)
    {
        setMinimumHeight(118);
        setFrameShape(QFrame::StyledPanel);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    void setAppearance(const WindTrail::Settings &settings)
    {
        m_settings = settings;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QFrame::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const double margin = 8 + 9.5 * m_settings.thickness;
        const QRectF area = QRectF(rect()).adjusted(margin, margin, -margin, -margin);
        if (area.isEmpty()) {
            return;
        }

        // A deliberate bend makes the smoothing control visible in the preview.
        const auto point = [&](double x, double y) {
            return QPointF(area.left() + x * area.width(), area.top() + y * area.height());
        };
        const WindTrail::Path path = WindTrail::smoothPath(
            {point(0, 0.8), point(0.23, 0.25), point(0.68, 0.75), point(1, 0.16)},
            m_settings.smoothness);
        QPainterPath line(path.first());
        for (qsizetype i = 1; i < path.size(); ++i) {
            line.lineTo(path[i]);
        }
        for (const auto &layer : WindTrail::layers(m_settings)) {
            QLinearGradient gradient(path.first(), path.last());
            QColor clear = layer.color;
            clear.setAlpha(0);
            gradient.setColorAt(0, clear);
            gradient.setColorAt(0.42, layer.color);
            gradient.setColorAt(1, layer.color);
            // Stroke short sections with round joins in a single filled outline.
            QPolygonF edge;
            QPolygonF opposite;
            constexpr int steps = 96;
            for (int i = 0; i <= steps; ++i) {
                const double t = double(i) / steps;
                const double u = std::min(1.0, t / 0.55);
                const double radius = layer.diameter * 0.5 * u * (2 - u);
                const QPointF p = line.pointAtPercent(t);
                const QPointF offset = QLineF::fromPolar(radius, line.angleAtPercent(t) + 90).p2();
                edge << p + offset;
                opposite << p - offset;
            }
            QPainterPath outline;
            outline.moveTo(edge.first());
            for (const auto &p : std::as_const(edge)) {
                outline.lineTo(p);
            }
            const double r = layer.diameter / 2;
            outline.arcTo(QRectF(path.last() - QPointF(r, r), QSizeF(2 * r, 2 * r)),
                          line.angleAtPercent(1) + 90, -180);
            for (auto it = opposite.crbegin(); it != opposite.crend(); ++it) {
                outline.lineTo(*it);
            }
            painter.fillPath(outline, gradient);
        }
    }

private:
    WindTrail::Settings m_settings;
};

WindTrailConfig::WindTrailConfig(QObject *parent,
                                 const KPluginMetaData &data)
    : KCModule(parent, data)
{
    auto *rootLayout = new QVBoxLayout(widget());

    auto *description = new QLabel(
        i18n("Customize the trail that follows fast pointer movements."),
        widget());
    description->setWordWrap(true);
    rootLayout->addWidget(description);

    m_preview = new WindTrailPreview(widget());
    rootLayout->addWidget(m_preview);

    auto *form = new QFormLayout();
    rootLayout->addLayout(form);

    m_preset = new QComboBox(widget());
    m_preset->addItem(i18n("Crimson Slash"));
    m_preset->addItem(i18n("Wind White"));
    m_preset->addItem(i18n("Ice Blue"));
    m_preset->addItem(i18n("Custom"));
    m_preset->addItem(i18n("System highlight"));
    form->addRow(i18n("Preset:"), m_preset);

    m_colorButton = new QPushButton(widget());
    form->addRow(i18n("Main color:"), m_colorButton);

    m_thickness = new QDoubleSpinBox(widget());
    m_thickness->setRange(0.35, 3.0);
    m_thickness->setSingleStep(0.05);
    m_thickness->setDecimals(2);
    m_thickness->setSuffix(QStringLiteral("×"));
    form->addRow(i18n("Thickness:"), m_thickness);

    m_intensity = new QDoubleSpinBox(widget());
    m_intensity->setRange(0.15, 2.0);
    m_intensity->setSingleStep(0.05);
    m_intensity->setDecimals(2);
    m_intensity->setSuffix(QStringLiteral("×"));
    form->addRow(i18n("Intensity:"), m_intensity);

    m_trailDuration = new QSpinBox(widget());
    m_trailDuration->setRange(120, 650);
    m_trailDuration->setSingleStep(10);
    m_trailDuration->setSuffix(i18n(" ms"));
    form->addRow(i18n("Trail duration:"), m_trailDuration);

    m_activationSpeed = new QSpinBox(widget());
    m_activationSpeed->setRange(100, 1600);
    m_activationSpeed->setSingleStep(20);
    m_activationSpeed->setSuffix(i18n(" px/s"));
    form->addRow(i18n("Minimum speed:"), m_activationSpeed);

    m_smoothness = new QSpinBox(widget());
    m_smoothness->setRange(0, 4);
    m_smoothness->setSingleStep(1);
    m_smoothness->setSpecialValueText(i18n("No smoothing"));
    form->addRow(i18n("Curve smoothness:"), m_smoothness);

    m_disableInFullscreen = new QCheckBox(
        i18n("Disable in full-screen apps and games"),
        widget());
    rootLayout->addWidget(m_disableInFullscreen);

    auto *about = new QLabel(
        i18n("WindTrail · by ProxyX · GPL-3.0-or-later"),
        widget());
    about->setAlignment(Qt::AlignRight);
    about->setEnabled(false);
    rootLayout->addWidget(about);
    rootLayout->addStretch(1);

    widget()->installEventFilter(this);
    connect(m_colorButton, &QPushButton::clicked, this, &WindTrailConfig::chooseColor);
    connect(m_preset, &QComboBox::currentIndexChanged, this, &WindTrailConfig::presetChanged);
    for (auto *spin : {m_thickness, m_intensity}) {
        connect(spin, &QDoubleSpinBox::valueChanged, this, &WindTrailConfig::settingsChanged);
    }
    for (auto *spin : {m_trailDuration, m_activationSpeed, m_smoothness}) {
        connect(spin, &QSpinBox::valueChanged, this, &WindTrailConfig::settingsChanged);
    }
    connect(m_disableInFullscreen, &QCheckBox::toggled, this, &WindTrailConfig::settingsChanged);
    load();
}

WindTrailConfig::Settings WindTrailConfig::currentSettings() const
{
    return Settings{
        .color = m_color,
        .useHighlight = m_preset->currentIndex() == Highlight,
        .thickness = m_thickness->value(),
        .intensity = m_intensity->value(),
        .duration = m_trailDuration->value(),
        .activationSpeed = m_activationSpeed->value(),
        .smoothness = m_smoothness->value(),
        .disableInFullscreen = m_disableInFullscreen->isChecked(),
    };
}

void WindTrailConfig::applySettings(const Settings &settings)
{
    m_loading = true;
    m_color = settings.color;
    Preset preset = Custom;
    if (settings.useHighlight) {
        preset = Highlight;
    } else if (m_color == WindTrail::Crimson) {
        preset = Crimson;
    } else if (m_color == WindTrail::White) {
        preset = White;
    } else if (m_color == WindTrail::Ice) {
        preset = Ice;
    }
    m_preset->setCurrentIndex(preset);
    m_thickness->setValue(settings.thickness);
    m_intensity->setValue(settings.intensity);
    m_trailDuration->setValue(settings.duration);
    m_activationSpeed->setValue(settings.activationSpeed);
    m_smoothness->setValue(settings.smoothness);
    m_disableInFullscreen->setChecked(settings.disableInFullscreen);
    m_loading = false;
    updateColorButton();
    settingsChanged();
}

void WindTrailConfig::load()
{
    const auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    m_savedSettings = Settings::read(KConfigGroup(config, WindTrail::Group));
    applySettings(m_savedSettings);
}

void WindTrailConfig::save()
{
    const Settings settings = currentSettings();
    const auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    KConfigGroup group(config, WindTrail::Group);
    settings.write(group);
    // KWin reparses kwinrc immediately on reconfigureEffect.
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
    config->syncNow();
#else
    config->sync();
#endif

    QDBusInterface interface(
        QStringLiteral("org.kde.KWin"),
        QStringLiteral("/Effects"),
        QStringLiteral("org.kde.kwin.Effects"),
        QDBusConnection::sessionBus());

    interface.call(
        QDBus::NoBlock,
        QStringLiteral("reconfigureEffect"),
        QStringLiteral("proxyx_windtrail"));

    m_savedSettings = settings;
    setNeedsSave(false);
    setRepresentsDefaults(settings == Settings{});
}

void WindTrailConfig::defaults()
{
    applySettings({});
}

void WindTrailConfig::chooseColor()
{
    const QColor selected = QColorDialog::getColor(
        currentSettings().effectiveColor(), widget(), i18n("Choose WindTrail color"));
    if (selected.isValid()) {
        auto settings = currentSettings();
        settings.useHighlight = false;
        settings.color = selected;
        applySettings(settings);
    }
}

void WindTrailConfig::presetChanged(int index)
{
    if (m_loading) {
        return;
    }
    switch (index) {
    case Crimson:
        m_color = WindTrail::Crimson;
        break;
    case White:
        m_color = WindTrail::White;
        break;
    case Ice:
        m_color = WindTrail::Ice;
        break;
    }
    updateColorButton();
    settingsChanged();
}

void WindTrailConfig::settingsChanged()
{
    if (!m_loading) {
        const auto settings = currentSettings();
        m_preview->setAppearance(settings);
        setNeedsSave(settings != m_savedSettings);
        setRepresentsDefaults(settings == Settings{});
    }
}

void WindTrailConfig::updateColorButton()
{
    const QColor color = currentSettings().effectiveColor();
    m_colorButton->setText(color.name().toUpper());
    m_colorButton->setStyleSheet(colorStyle(color));
}

bool WindTrailConfig::eventFilter(QObject *object, QEvent *event)
{
    if (object == widget() && event->type() == QEvent::PaletteChange && currentSettings().useHighlight) {
        updateColorButton();
        m_preview->update();
    }
    return KCModule::eventFilter(object, event);
}

} // namespace KWin

#include "windtrail_config.moc"
#include "moc_windtrail_config.cpp"
