cmake_minimum_required(VERSION 3.21)
project(dupleo VERSION 0.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
include(GNUInstallDirs)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Concurrent Network Pdf Qml Quick QuickControls2 Svg)
qt_policy(SET QTP0001 NEW)
find_package(Qt6 6.8 OPTIONAL_COMPONENTS LinguistTools)
find_package(KF6Kirigami REQUIRED)
find_package(ZLIB REQUIRED)
find_package(TIFF REQUIRED)

add_library(dupleo_core STATIC
    src/document/document.cpp
    src/document/import.cpp
    src/export/export.cpp
    src/pdf/pdf.cpp
    src/scanner/sane.cpp
    src/scanner/scanner.cpp
    src/session/session.cpp
)
target_include_directories(dupleo_core PUBLIC src)
target_link_libraries(dupleo_core PUBLIC Qt6::Core Qt6::Gui Qt6::Network Qt6::Pdf ZLIB::ZLIB TIFF::TIFF)

add_library(dupleo_backend STATIC
    src/backend/compression.cpp
    src/backend/controller.cpp
    src/backend/documentmodel.cpp
    src/backend/imageprovider.cpp
    src/backend/preview.cpp
    src/backend/requests.cpp
    src/backend/scannersetup.cpp
    src/backend/sessions.cpp
    src/backend/workflow.cpp
)
target_link_libraries(dupleo_backend PUBLIC dupleo_core Qt6::Qml Qt6::Quick Qt6::Concurrent)
target_compile_definitions(dupleo_backend PUBLIC
    DUPLEO_VERSION="${PROJECT_VERSION}"
    DUPLEO_TRANSLATIONS="${CMAKE_INSTALL_FULL_DATADIR}/dupleo/translations"
)

qt_add_executable(dupleo src/main.cpp src/capture.cpp resources/dupleo.qrc)
target_link_libraries(dupleo PRIVATE dupleo_backend Qt6::QuickControls2 Qt6::Svg KF6::Kirigami)

qt_add_qml_module(dupleo
    URI Dupleo
    VERSION 1.0
    QML_FILES
        src/qml/Main.qml
        src/qml/AboutSheet.qml
        src/qml/AssignSheet.qml
        src/qml/CustomSheet.qml
        src/qml/EditButton.qml
        src/qml/EditToolbar.qml
        src/qml/FlipIllustration.qml
        src/qml/FlipView.qml
        src/qml/LandingView.qml
        src/qml/OrderSheet.qml
        src/qml/PageList.qml
        src/qml/PdfSheet.qml
        src/qml/PreviewPane.qml
        src/qml/RenameSheet.qml
        src/qml/ScannerSheet.qml
        src/qml/SessionsSheet.qml
        src/qml/SettingsSheet.qml
        src/qml/StartCard.qml
        src/qml/StatusFooter.qml
        src/qml/StepHeader.qml
        src/qml/TargetSheet.qml
        src/qml/VariantPanel.qml
        src/qml/WorkView.qml
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    add_executable(dupleo_tests tests/core.cpp)
    target_link_libraries(dupleo_tests PRIVATE dupleo_core Qt6::Test)
    add_test(NAME dupleo_core COMMAND dupleo_tests)
    set_tests_properties(dupleo_core PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(dupleo_workflow_tests tests/workflow.cpp)
    target_link_libraries(dupleo_workflow_tests PRIVATE dupleo_backend Qt6::Test)
    target_compile_definitions(dupleo_workflow_tests PRIVATE DUPLEO_SAMPLE_IMAGE="${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/dupleo.svg")
    add_test(NAME dupleo_workflow COMMAND dupleo_workflow_tests)
    set_tests_properties(dupleo_workflow PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)
endif()

install(TARGETS dupleo RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/dupleo.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES resources/icons/dupleo.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES README.md LICENSE CHANGELOG.md docs/scanner-investigation.md docs/architecture.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/dupleo)

if(Qt6LinguistTools_FOUND)
    set(DUPLEO_TS resources/translations/dupleo_sl.ts resources/translations/dupleo_de.ts)
    qt_add_lupdate(dupleo
        SOURCE_TARGETS dupleo dupleo_backend
        TS_FILES ${DUPLEO_TS}
        OPTIONS -no-obsolete)
    qt_add_lrelease(dupleo TS_FILES ${DUPLEO_TS} QM_FILES_OUTPUT_VARIABLE DUPLEO_QM)
    install(FILES ${DUPLEO_QM} DESTINATION ${CMAKE_INSTALL_DATADIR}/dupleo/translations)
endif()

set(CPACK_PACKAGE_NAME "dupleo")
set(CPACK_PACKAGE_VENDOR "Dupleo")
set(CPACK_PACKAGE_CONTACT "Dupleo maintainers")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Manual duplex scanning and PDF compression")
set(CPACK_DEBIAN_PACKAGE_SECTION "graphics")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "sane-utils, sane-airscan, xdg-utils, qml6-module-org-kde-kirigami, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-dialogs, qml6-module-org-kde-qqc2desktopstyle | qml6-module-org-kde-breeze, qt6-svg-plugins, qt6-image-formats-plugins")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, libsane-hpaio, kf6-breeze-icon-theme")
set(CPACK_GENERATOR DEB)
include(CPack)
