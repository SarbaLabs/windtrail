add_library(windtrail_common STATIC settings.cpp settings.h trail.cpp trail.h)
set_target_properties(windtrail_common PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(windtrail_common PUBLIC Qt6::Gui KF6::ConfigGui)

target_include_directories(windtrail_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_library(windtrail_renderer OBJECT renderer.cpp renderer.h)
set_target_properties(windtrail_renderer PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(windtrail_renderer PUBLIC windtrail_common KWin::kwin)

kcoreaddons_add_plugin(proxyx_windtrail
    INSTALL_NAMESPACE "kwin/effects/plugins"
)

target_sources(proxyx_windtrail PRIVATE
    main.cpp
    windtrail.cpp
    windtrail.h
)

# CMake's automoc scanner does not know this KWin macro by default.
set_property(TARGET proxyx_windtrail APPEND PROPERTY
    AUTOMOC_MACRO_NAMES KWIN_EFFECT_FACTORY)

# Starting with the Plasma 6.8 beta, paintScreen reports rendering failures.
if(KWin_VERSION VERSION_GREATER_EQUAL 6.7.90)
    target_compile_definitions(proxyx_windtrail PRIVATE WINDTRAIL_PAINT_RETURNS_BOOL)
endif()

target_link_libraries(proxyx_windtrail PRIVATE
    windtrail_renderer
)

kcoreaddons_add_plugin(kwin_proxyx_windtrail_config
    INSTALL_NAMESPACE "kwin/effects/configs"
)

target_sources(kwin_proxyx_windtrail_config PRIVATE
    windtrail_config.cpp
    windtrail_config.h
)

target_link_libraries(kwin_proxyx_windtrail_config PRIVATE
    windtrail_common
    KF6::I18n
    Qt6::DBus
    Qt6::Gui
    Qt6::Widgets
    KF6::CoreAddons
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::KCMUtils
)
target_compile_definitions(kwin_proxyx_windtrail_config PRIVATE TRANSLATION_DOMAIN="kwin_windtrail")

qt_add_resources(windtrail_renderer "windtrail_shaders"
    PREFIX "/windtrail"
    FILES ribbon.vert ribbon.frag
)
