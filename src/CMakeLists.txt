add_library(poreviewcore STATIC
    core/pofile.cpp
    core/checks.cpp
    core/glossary.cpp
    core/translationmemory.cpp
)
target_include_directories(poreviewcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core)
target_link_libraries(poreviewcore PUBLIC Qt6::Core KF6::I18n)

add_library(poreviewapp STATIC
    app/mainwindow.cpp
    app/entrymodel.cpp
)
target_include_directories(poreviewapp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_link_libraries(poreviewapp PUBLIC
    poreviewcore
    Qt6::Widgets
    KF6::ConfigCore
    KF6::I18n
    KF6::WidgetsAddons
    KF6::XmlGui
)
qt_add_resources(poreviewapp poreviewstudioui
    PREFIX /kxmlgui5/poreviewstudio
    BASE app
    FILES app/poreviewstudioui.rc
)

set(ICON_DIR ${CMAKE_SOURCE_DIR}/data/icons)
set(APP_ICONS
    ${ICON_DIR}/16-apps-poreviewstudio.png
    ${ICON_DIR}/32-apps-poreviewstudio.png
    ${ICON_DIR}/48-apps-poreviewstudio.png
    ${ICON_DIR}/64-apps-poreviewstudio.png
    ${ICON_DIR}/128-apps-poreviewstudio.png
    ${ICON_DIR}/256-apps-poreviewstudio.png
)
add_executable(poreviewstudio
    app/main.cpp
)
ecm_add_app_icon(APP_ICON_SOURCES ICONS ${APP_ICONS})
target_sources(poreviewstudio PRIVATE ${APP_ICON_SOURCES})
qt_add_resources(poreviewstudio appicon
    PREFIX /icons
    BASE ${ICON_DIR}
    FILES ${APP_ICONS}
)
target_link_libraries(poreviewstudio PRIVATE poreviewapp KF6::CoreAddons)
if(WIN32)
    set_target_properties(poreviewstudio PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

add_library(poreviewcli STATIC
    cli/clirunner.cpp
)
target_include_directories(poreviewcli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/cli)
target_link_libraries(poreviewcli PUBLIC poreviewcore)

add_executable(po-review-check
    cli/main.cpp
)
target_link_libraries(po-review-check PRIVATE poreviewcli)

install(TARGETS poreviewstudio po-review-check ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
