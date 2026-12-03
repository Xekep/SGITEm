cmake_minimum_required(VERSION 3.21)

project(calibrate-sgitem LANGUAGES C CXX)
include(CTest)
option(BUILD_KEYGEN_TEST "Build the local KeyGenTest utility" OFF)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Keep Debug behavior, but do not embed debug symbols into binaries.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    if(MINGW OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        string(APPEND CMAKE_C_FLAGS_DEBUG " -g0")
        string(APPEND CMAKE_CXX_FLAGS_DEBUG " -g0")
    endif()
endif()

if(NOT DEFINED APP_OUTPUT_DIR)
    set(APP_OUTPUT_DIR "${CMAKE_SOURCE_DIR}/build")
endif()
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${APP_OUTPUT_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG "${APP_OUTPUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE "${APP_OUTPUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_DEBUG "${APP_OUTPUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${APP_OUTPUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_DEBUG "${APP_OUTPUT_DIR}")

find_package(Qt6 6.12.1 REQUIRED COMPONENTS Core Gui Widgets OpenGLWidgets SerialPort Network Svg)

set(VERSION_MAJOR 4)
set(VERSION_MINOR 0)
set(VERSION_MICRO 1)
set(BUILD_NUMBER_FILE "${CMAKE_SOURCE_DIR}/.state/build.txt")
set(VERSION_HEADER "${APP_OUTPUT_DIR}/generated/build_version.h")
set(INCREMENT_SCRIPT "${CMAKE_SOURCE_DIR}/tools/increment_build.cmake")
set(BUILD_NUMBER_OVERRIDE_ARG "")
set(ACTIVATION_PUBLIC_KEY_FILE "${CMAKE_SOURCE_DIR}/keygen/keys/activation_public.key")
set(ACTIVATION_PRIVATE_KEY_FILE "${CMAKE_SOURCE_DIR}/keygen/keys/activation_private.key")
set(ACTIVATION_PUBLIC_HEADER "${APP_OUTPUT_DIR}/generated/activation_public_key.h")
set(ACTIVATION_KEYPAIR_HEADER "${APP_OUTPUT_DIR}/generated/activation_keypair.h")
set(EMBED_ACTIVATION_KEYS_SCRIPT "${CMAKE_SOURCE_DIR}/tools/embed_activation_keys.cmake")

if(DEFINED ENV{BUILD_NUMBER_OVERRIDE} AND NOT "$ENV{BUILD_NUMBER_OVERRIDE}" STREQUAL "")
    set(BUILD_NUMBER_OVERRIDE "$ENV{BUILD_NUMBER_OVERRIDE}")
    set(BUILD_NUMBER_OVERRIDE_ARG "-DBUILD_NUMBER_OVERRIDE=${BUILD_NUMBER_OVERRIDE}")
endif()

execute_process(
    COMMAND ${CMAKE_COMMAND}
    -DBUILD_NUMBER_FILE=${BUILD_NUMBER_FILE}
    -DVERSION_MAJOR=${VERSION_MAJOR}
    -DVERSION_MINOR=${VERSION_MINOR}
    -DVERSION_MICRO=${VERSION_MICRO}
    -DOUTPUT_HEADER=${VERSION_HEADER}
    -DINCREMENT=0
    ${BUILD_NUMBER_OVERRIDE_ARG}
    -P ${INCREMENT_SCRIPT}
)

execute_process(
    COMMAND ${CMAKE_COMMAND}
    -DINPUT_PUBLIC_KEY_FILE=${ACTIVATION_PUBLIC_KEY_FILE}
    -DINPUT_PRIVATE_KEY_FILE=${ACTIVATION_PRIVATE_KEY_FILE}
    -DOUTPUT_PUBLIC_HEADER=${ACTIVATION_PUBLIC_HEADER}
    -DOUTPUT_KEYPAIR_HEADER=${ACTIVATION_KEYPAIR_HEADER}
    -P ${EMBED_ACTIVATION_KEYS_SCRIPT}
)

add_custom_target(increment_version ALL
    COMMAND ${CMAKE_COMMAND}
            -DBUILD_NUMBER_FILE=${BUILD_NUMBER_FILE}
            -DVERSION_MAJOR=${VERSION_MAJOR}
            -DVERSION_MINOR=${VERSION_MINOR}
            -DVERSION_MICRO=${VERSION_MICRO}
            -DOUTPUT_HEADER=${VERSION_HEADER}
            -DINCREMENT=1
            ${BUILD_NUMBER_OVERRIDE_ARG}
            -P ${INCREMENT_SCRIPT}
    BYPRODUCTS ${VERSION_HEADER}
    COMMENT "Increment build version"
    VERBATIM
)

add_custom_target(generate_activation_key_headers ALL
    COMMAND ${CMAKE_COMMAND}
            -DINPUT_PUBLIC_KEY_FILE=${ACTIVATION_PUBLIC_KEY_FILE}
            -DINPUT_PRIVATE_KEY_FILE=${ACTIVATION_PRIVATE_KEY_FILE}
            -DOUTPUT_PUBLIC_HEADER=${ACTIVATION_PUBLIC_HEADER}
            -DOUTPUT_KEYPAIR_HEADER=${ACTIVATION_KEYPAIR_HEADER}
            -P ${EMBED_ACTIVATION_KEYS_SCRIPT}
    DEPENDS
        ${ACTIVATION_PUBLIC_KEY_FILE}
        ${ACTIVATION_PRIVATE_KEY_FILE}
    BYPRODUCTS
        ${ACTIVATION_PUBLIC_HEADER}
        ${ACTIVATION_KEYPAIR_HEADER}
    COMMENT "Embedding activation key material"
    VERBATIM
)

function(enable_qt_deploy target_name)
    if(WIN32)
        get_target_property(_qmake_executable Qt6::qmake IMPORTED_LOCATION)
        get_filename_component(_qt_bin_dir "${_qmake_executable}" DIRECTORY)
        find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")
        if(WINDEPLOYQT_EXECUTABLE)
            add_custom_command(TARGET ${target_name} POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                        --compiler-runtime
                        --no-translations
                        --no-system-d3d-compiler
                        --no-system-dxc-compiler
                        --no-opengl-sw
                        --dir "$<TARGET_FILE_DIR:${target_name}>"
                        "$<TARGET_FILE:${target_name}>"
                COMMENT "Deploying Qt runtime for ${target_name}"
                VERBATIM
            )
        endif()
    endif()
endfunction()

set(SGITEM_CORE_SOURCES
    protocol/sgitemprotocol.cpp
    protocol/freshreadstate.cpp
    protocol/modern/modbusencrypt.cpp
    protocol/modern/modbusprotocol.cpp
    protocol/legacy/legacyprotocol.cpp
    protocol/legacy/legacywriteflow.cpp
    protocol/legacy/legacywritehelpers.cpp
    protocol/protocolhandler.cpp
    protocol/protocolreadcycle.cpp
    protocol/protocolsessionstate.cpp
    protocol/sgitemwriteplanner.cpp
    protocol/protocolcodec.cpp
    utils/tracelogger.cpp
)

set(SGITEM_CORE_HEADERS
    domain/sgitem.h
    domain/fixed.h
    domain/sgitemdata.h
    protocol/model/sgitempayload.h
    device/port.h
    device/protocolinfo.h
    device/devicesnapshot.h
    protocol/sgitemprotocol.h
    protocol/freshreadstate.h
    protocol/modern/modbusencrypt.h
    protocol/modern/crc16.h
    protocol/modern/diffiehellman.h
    protocol/modern/teacipher.h
    protocol/modern/modbusprotocol.h
    protocol/legacy/legacyprotocol.h
    protocol/legacy/legacywriteflow.h
    protocol/legacy/legacywritehelpers.h
    protocol/protocolhandler.h
    protocol/protocolreadcycle.h
    protocol/protocolsessionstate.h
    protocol/sgitemwriteplanner.h
    protocol/protocolcodec.h
    utils/tracelogger.h
)

set(SGITEM_RUNTIME_QT_SOURCES
    device/devicesnapshotcache.cpp
    device/sensordiscovery.cpp
    device/serialport.cpp
    device/devicebackend.cpp
    device/threadeddevicesession.cpp
)

set(SGITEM_RUNTIME_QT_HEADERS
    device/devicesnapshotcache.h
    device/sensordiscovery.h
    domain/sensordiscovery.h
    device/serialport.h
    device/devicesession.h
    device/devicesnapshot.h
    device/devicebackend.h
    device/threadeddevicesession.h
    device/port.h
    device/protocolinfo.h
)

set(SGITEM_APP_SOURCES
    crypto/bigint.cpp
    crypto/mini-gmp.c
    crypto/qrsaencryption.cpp
    main.cpp
    app/ui/windows/mainwindow.cpp
    app/ui/windowchrome.cpp
    app/ui/windows/settingswindow.cpp
    app/core/settings.cpp
    app/core/pollsignalstats.cpp
    app/core/calibrationstatuschecker.cpp
    app/core/pollingprobescheduler.cpp
    app/core/activationkeystore.cpp
    app/core/activationkeyvalidator.cpp
    app/core/hardwarefingerprintservice.cpp
    app/ui/windows/loadingwindow.cpp
    app/ui/windows/addresscontrolpanel.cpp
    app/ui/widgets/linkqualitybarwidget.cpp
    app/ui/widgets/loadingindicatorwidget.cpp
    app/ui/widgets/richtextpushbutton.cpp
    app/ui/windows/progresswindow.cpp
    app/ui/windows/enteringkeycode.cpp
    app/ui/windows/activatewindow.cpp
    app/ui/windows/calibrationtab.cpp
    app/core/activate.cpp
    app/core/chart.cpp
    app/orchestration/calibrationorchestrator.cpp
    app/orchestration/devicesessionmanager.cpp
    app/orchestration/operationorchestrator.cpp
    app/orchestration/primarysettingsorchestrator.cpp
    app/orchestration/singleinstanceservice.cpp
    app/orchestration/pollingdeviceactions.cpp
    app/orchestration/pollingnavigation.cpp
    app/orchestration/pollingorchestrator.cpp
    app/orchestration/pollingresponseorchestrator.cpp
    app/orchestration/pollingtableorchestrator.cpp
    app/ui/windows/primarysettingstab.cpp
    app/ui/windows/primarysettingsfeedback.cpp
    app/features/pollingtabsfeature.cpp
    app/features/pollingvisualsfeature.cpp
    app/features/pollingstatusfeature.cpp
    app/features/pollingsignalfeature.cpp
    app/features/mainwindowbootstrapfeature.cpp
    app/features/appshutdownfeature.cpp
    app/features/polldriverfeature.cpp
    app/features/activationuifeature.cpp
    app/features/operationlaunchfeature.cpp
    app/features/portlifecyclefeature.cpp
    app/presentation/presenters/portcontrolspresenter.cpp
    app/features/rangewritefeature.cpp
    app/ui/windows/workmodetab.cpp
    app/features/devicewindows/devicewindowsfeature.cpp
    app/features/primarysettings/primarysettingsreadflowfeature.cpp
    app/features/primarysettings/primarysettingswriteflow.cpp
    workflow/workflowcontroller.cpp
    app/ui/windows/aboutwindow.cpp
    app/ui/trend/trendwindow.cpp
    app/ui/trend/sgitemtrendwindowadapter.cpp
    app/ui/trend/trendplotwidget.cpp
    app/ui/trend/trendplotrenderer.cpp
    app/ui/trend/trendplotseries.cpp
    app/ui/trend/trendruler.cpp
    app/ui/trend/trendstatistics.cpp
    app/ui/trend/trendviewport.cpp
    app/ui/trend/trendeventdetector.cpp
    app/ui/trend/trendinfoformatter.cpp
    app/ui/systeminfo/systeminfowindow.cpp
    app/ui/services/tempcompchartservice.cpp
    app/ui/services/trendcsvexporter.cpp
    app/presentation/controllers/polling/pollcadencecontroller.cpp
    app/presentation/controllers/headerdragselectioncontroller.cpp
    app/presentation/controllers/contextmenu/menucoordinator.cpp
    app/presentation/controllers/statusbarcoordinator.cpp
    app/presentation/controllers/devicewindowscontroller.cpp
    app/presentation/controllers/operationqueuecontroller.cpp
    app/presentation/controllers/polling/pollenginecontroller.cpp
    app/presentation/controllers/primarysettingscontroller.cpp
    app/presentation/controllers/tabflowcoordinator.cpp
    app/presentation/controllers/workmodestopwatchcontroller.cpp
    app/presentation/presenters/polling/pollpresenter.cpp
    app/presentation/presenters/writeoperationspresenter.cpp
    app/presentation/presenters/calibration/calibrationwritepresenter.cpp
    app/presentation/presenters/operationqueuepresenter.cpp
    app/presentation/presenters/statusbarpresenter.cpp
    app/presentation/presenters/resetpresenter.cpp
    app/presentation/presenters/polling/pollviewpresenter.cpp
    app/presentation/presenters/systeminfotablepresenter.cpp
    app/presentation/presenters/tablerowstatepresenter.cpp
    app/presentation/presenters/devicecontextmenupresenter.cpp
    app/presentation/presenters/devicetablepresenter.cpp
    app/presentation/presenters/settings/settingstempcomppresenter.cpp
    app/presentation/presenters/settings/settingswritepresenter.cpp
    app/presentation/presenters/settings/settingsvalidationpresenter.cpp
    app/presentation/presenters/settings/settingsreadpresenter.cpp
    app/presentation/presenters/polling/pollrowstylepresenter.cpp
    app/presentation/presenters/polling/pollheaderpresenter.cpp
)

set(SGITEM_APP_HEADERS
    crypto/bigint.h
    crypto/mini-gmp.h
    crypto/minigmp_global.h
    crypto/qrsaencryption.h
    app/ui/windows/mainwindow.h
    app/ui/windowchrome.h
    app/ui/windows/settingswindow.h
    app/core/settings.h
    app/core/pollsignalstats.h
    app/core/calibrationstatuschecker.h
    app/core/pollingprobescheduler.h
    app/core/accesskeys.h
    app/core/activationkeystore.h
    app/core/activationkeyvalidator.h
    app/ui/windows/loadingwindow.h
    app/ui/windows/addresscontrolpanel.h
    app/ui/widgets/linkqualitybarwidget.h
    app/ui/widgets/loadingindicatorwidget.h
    app/ui/widgets/richtextpushbutton.h
    app/ui/windows/progresswindow.h
    app/ui/windows/enteringkeycode.h
    app/ui/windows/activatewindow.h
    app/ui/windows/calibrationtab.h
    app/core/activate.h
    app/core/chart.h
    app/core/hardwarefingerprintservice.h
    app/orchestration/calibrationorchestrator.h
    app/orchestration/devicesessionmanager.h
    app/orchestration/operationorchestrator.h
    app/orchestration/primarysettingsorchestrator.h
    app/orchestration/singleinstanceservice.h
    app/orchestration/pollingresponseorchestrator.h
    app/orchestration/pollingtableorchestrator.h
    app/core/ledindicator.h
    app/orchestration/pollingdeviceactions.h
    app/orchestration/pollingconstants.h
    app/orchestration/pollingnavigation.h
    app/orchestration/pollingorchestrator.h
    app/ui/windows/primarysettingstab.h
    app/ui/windows/primarysettingsfeedback.h
    app/ui/windows/primarysettingsformfields.h
    app/features/pollingtabsfeature.h
    app/features/pollingvisualsfeature.h
    app/features/pollingstatusfeature.h
    app/features/pollingsignalfeature.h
    app/features/mainwindowbootstrapfeature.h
    app/features/appshutdownfeature.h
    app/features/polldriverfeature.h
    app/features/activationuifeature.h
    app/features/operationlaunchfeature.h
    app/features/portlifecyclefeature.h
    app/presentation/presenters/portcontrolspresenter.h
    app/presentation/models/operationfeedback.h
    app/features/rangewritefeature.h
    app/ui/windows/workmodetab.h
    app/features/devicewindows/devicewindowsfeature.h
    app/features/primarysettings/primarysettingsreadflowfeature.h
    app/features/primarysettings/primarysettingswriteflow.h
    workflow/workflowcontroller.h
    workflow/calibrationbatch.h
    workflow/rangeoperationprogress.h
    workflow/workflowtypes.h
    app/ui/windows/aboutwindow.h
    app/ui/trend/trendwindow.h
    app/ui/trend/trendwindowadapter.h
    app/ui/trend/sgitemtrendwindowadapter.h
    app/ui/trend/trendplotwidget.h
    app/ui/trend/trendplotrenderer.h
    app/ui/trend/trendplotseries.h
    app/ui/trend/trendruler.h
    app/ui/trend/trendstatistics.h
    app/ui/trend/trendviewport.h
    app/ui/trend/trendeventdetector.h
    app/ui/trend/trendinfoformatter.h
    app/ui/trend/trendtypes.h
    app/ui/systeminfo/systeminfowindow.h
    app/ui/services/tempcompchartservice.h
    app/ui/services/trendcsvexporter.h
    app/presentation/controllers/polling/pollcadencecontroller.h
    app/presentation/controllers/headerdragselectioncontroller.h
    app/presentation/controllers/contextmenu/menucoordinator.h
    app/presentation/controllers/statusbarcoordinator.h
    app/presentation/controllers/devicewindowscontroller.h
    app/presentation/controllers/operationqueuecontroller.h
    app/presentation/controllers/polling/pollenginecontroller.h
    app/presentation/controllers/primarysettingscontroller.h
    app/presentation/controllers/tabflowcoordinator.h
    app/presentation/controllers/workmodestopwatchcontroller.h
    app/presentation/presenters/polling/pollpresenter.h
    app/presentation/presenters/writeoperationspresenter.h
    app/presentation/presenters/calibration/calibrationwritepresenter.h
    app/presentation/presenters/operationqueuepresenter.h
    app/presentation/presenters/statusbarpresenter.h
    app/presentation/presenters/resetpresenter.h
    app/presentation/presenters/polling/pollviewpresenter.h
    app/presentation/presenters/systeminfotablepresenter.h
    app/presentation/presenters/tablerowstatepresenter.h
    app/presentation/presenters/devicecontextmenupresenter.h
    app/presentation/presenters/devicetablepresenter.h
    app/presentation/presenters/settings/settingstempcomppresenter.h
    app/presentation/presenters/settings/settingswritepresenter.h
    app/presentation/presenters/settings/settingsvalidationpresenter.h
    app/presentation/presenters/settings/settingsreadpresenter.h
    app/presentation/presenters/polling/pollrowstylepresenter.h
    app/presentation/presenters/polling/pollheaderpresenter.h
    app/presentation/models/deviceuistate.h
    app/ui/theme.h
)

set(SGITEM_FORMS
    app/ui/windows/mainwindow.ui
    app/ui/windows/settingswindow.ui
    app/ui/windows/loadingwindow.ui
    app/ui/windows/progresswindow.ui
    app/ui/windows/enteringkeycode.ui
    app/ui/windows/activatewindow.ui
    app/ui/windows/aboutwindow.ui
)

set(SGITEM_PLATFORM_SOURCES)
if(WIN32)
    list(APPEND SGITEM_PLATFORM_SOURCES resources/SGITEM_resource.rc)
endif()

add_library(sgitemcore STATIC
    ${SGITEM_CORE_SOURCES}
    ${SGITEM_CORE_HEADERS}
)

set_target_properties(sgitemcore PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    AUTOMOC_COMPILER_PREDEFINES OFF
)

target_include_directories(sgitemcore PUBLIC
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(sgitemcore PUBLIC
    Qt6::Core
    Qt6::SerialPort
    Qt6::Network
)

add_library(sgitemruntimeqt STATIC
    ${SGITEM_RUNTIME_QT_SOURCES}
    ${SGITEM_RUNTIME_QT_HEADERS}
)

set_target_properties(sgitemruntimeqt PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    AUTOMOC_COMPILER_PREDEFINES OFF
)

target_include_directories(sgitemruntimeqt PUBLIC
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(sgitemruntimeqt PUBLIC
    sgitemcore
    Qt6::Core
    Qt6::SerialPort
    Qt6::Network
)

qt_add_executable(SGITEM WIN32
    ${SGITEM_APP_SOURCES}
    ${SGITEM_APP_HEADERS}
    ${SGITEM_FORMS}
    resources/res.qrc
    resources/fonts.qrc
    ${SGITEM_PLATFORM_SOURCES}
)

set_target_properties(SGITEM PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    AUTOMOC_COMPILER_PREDEFINES OFF
)

target_include_directories(SGITEM PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/crypto
    ${APP_OUTPUT_DIR}/generated
)

if(MINGW)
    target_compile_options(SGITEM PRIVATE -mno-ms-bitfields)
endif()

if(MINGW OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_link_libraries(SGITEM PRIVATE
        -Wl,--start-group
        sgitemruntimeqt
        sgitemcore
        -Wl,--end-group
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::OpenGLWidgets
        Qt6::SerialPort
        Qt6::Network
        Qt6::Svg
    )
else()
    target_link_libraries(SGITEM PRIVATE
        sgitemruntimeqt
        sgitemcore
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::OpenGLWidgets
        Qt6::SerialPort
        Qt6::Network
        Qt6::Svg
    )
endif()

add_dependencies(SGITEM increment_version generate_activation_key_headers)
enable_qt_deploy(SGITEM)

set(COM_SMOKETEST_SOURCES
    tools/com_bus_smoketest.cpp
)

qt_add_executable(com_bus_smoketest
    ${COM_SMOKETEST_SOURCES}
)

set_target_properties(com_bus_smoketest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    AUTOMOC_COMPILER_PREDEFINES OFF
    WIN32_EXECUTABLE FALSE
)

target_include_directories(com_bus_smoketest PRIVATE
    ${CMAKE_SOURCE_DIR}
)

if(MINGW)
    target_compile_options(com_bus_smoketest PRIVATE -mno-ms-bitfields)
endif()

if(MINGW OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_link_libraries(com_bus_smoketest PRIVATE
        -Wl,--start-group
        sgitemruntimeqt
        sgitemcore
        -Wl,--end-group
        Qt6::Core
        Qt6::SerialPort
        Qt6::Network
    )
else()
    target_link_libraries(com_bus_smoketest PRIVATE
        sgitemruntimeqt
        sgitemcore
        Qt6::Core
        Qt6::SerialPort
        Qt6::Network
    )
endif()

if(BUILD_KEYGEN_TEST)
    add_subdirectory(keygen)
endif()

if(BUILD_TESTING)
    find_package(Qt6 6.12.1 REQUIRED COMPONENTS Test)

    add_executable(device_protocol_test
        tests/device_protocol_test.cpp
        app/features/primarysettings/primarysettingsreadflowfeature.cpp
        app/features/primarysettings/primarysettingswriteflow.cpp
    )
    target_link_libraries(device_protocol_test PRIVATE sgitemruntimeqt Qt6::Test)

    qt_add_executable(desktop_ui_test
        tests/desktop_ui_test.cpp
        app/presentation/controllers/contextmenu/menucoordinator.cpp
        app/presentation/presenters/devicecontextmenupresenter.cpp
        app/features/rangewritefeature.cpp
        app/presentation/models/operationfeedback.h
        app/presentation/controllers/statusbarcoordinator.cpp
        app/presentation/presenters/portcontrolspresenter.cpp
        app/presentation/presenters/statusbarpresenter.cpp
        app/presentation/presenters/writeoperationspresenter.cpp
        app/ui/widgets/loadingindicatorwidget.cpp
        app/ui/windows/loadingwindow.cpp
        app/ui/windows/loadingwindow.ui
        app/ui/windows/progresswindow.cpp
        app/ui/windows/progresswindow.ui
        app/core/calibrationstatuschecker.cpp
        app/core/settings.cpp
        app/features/pollingvisualsfeature.cpp
        app/orchestration/calibrationorchestrator.cpp
        app/orchestration/pollingtableorchestrator.cpp
        app/presentation/controllers/operationqueuecontroller.cpp
        app/presentation/controllers/headerdragselectioncontroller.cpp
        app/presentation/controllers/polling/pollcadencecontroller.cpp
        app/presentation/controllers/polling/pollenginecontroller.cpp
        app/presentation/controllers/workmodestopwatchcontroller.cpp
        app/presentation/presenters/devicetablepresenter.cpp
        app/presentation/presenters/calibration/calibrationwritepresenter.cpp
        app/presentation/presenters/operationqueuepresenter.cpp
        app/presentation/presenters/polling/pollheaderpresenter.cpp
        app/presentation/presenters/polling/pollrowstylepresenter.cpp
        app/presentation/presenters/resetpresenter.cpp
        app/presentation/presenters/tablerowstatepresenter.cpp
        app/ui/widgets/richtextpushbutton.cpp
        app/ui/windows/calibrationtab.cpp
        app/ui/windows/primarysettingstab.cpp
        app/ui/windows/primarysettingsfeedback.cpp
        app/ui/windows/workmodetab.cpp
        app/ui/windows/mainwindow.ui
        resources/res.qrc
        workflow/workflowcontroller.cpp
    )
    target_include_directories(desktop_ui_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(desktop_ui_test PRIVATE Qt6::Widgets Qt6::Test)
    set_target_properties(desktop_ui_test PROPERTIES
        AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/app/ui/windows"
    )

    qt_add_executable(trend_components_test
        tests/trend_components_test.cpp
        app/ui/trend/trendinfoformatter.cpp
        app/ui/trend/trendplotrenderer.cpp
        app/ui/trend/trendplotseries.cpp
        app/ui/trend/trendruler.cpp
        app/ui/trend/trendstatistics.cpp
        app/ui/trend/trendviewport.cpp
    )
    target_include_directories(trend_components_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(trend_components_test PRIVATE Qt6::Gui Qt6::Test)

    foreach(test_target IN ITEMS device_protocol_test desktop_ui_test trend_components_test)
        set_target_properties(${test_target} PROPERTIES AUTOMOC_COMPILER_PREDEFINES OFF)
        if(MINGW)
            target_compile_options(${test_target} PRIVATE -mno-ms-bitfields)
        endif()
        if(WIN32)
            add_test(NAME ${test_target} COMMAND ${CMAKE_COMMAND} -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>$<SEMICOLON>$ENV{PATH}"
                $<TARGET_FILE:${test_target}> -o -,txt)
        else()
            add_test(NAME ${test_target} COMMAND ${test_target} -o -,txt)
        endif()
        set_tests_properties(${test_target} PROPERTIES TIMEOUT 30)
    endforeach()
    qt_add_executable(appsettings_smoketest
        tests/appsettings_smoketest.cpp
        app/core/activationkeystore.cpp
        app/core/hardwarefingerprintservice.cpp
        app/core/settings.cpp
    )

    set_target_properties(appsettings_smoketest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    )

    target_include_directories(appsettings_smoketest PRIVATE
        ${CMAKE_SOURCE_DIR}
    )

    target_link_libraries(appsettings_smoketest PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Widgets
    )

    add_test(NAME appsettings_smoketest COMMAND appsettings_smoketest)

    set(widget_test_environment "QT_QPA_PLATFORM=offscreen")
    if(TARGET Qt6::QOffscreenIntegrationPlugin)
        get_target_property(offscreen_plugin_type Qt6::QOffscreenIntegrationPlugin TYPE)
        if(offscreen_plugin_type STREQUAL "STATIC_LIBRARY")
            qt_import_plugins(desktop_ui_test INCLUDE_BY_TYPE platforms Qt6::QOffscreenIntegrationPlugin)
            qt_import_plugins(trend_components_test INCLUDE_BY_TYPE platforms Qt6::QOffscreenIntegrationPlugin)
            qt_import_plugins(appsettings_smoketest INCLUDE_BY_TYPE platforms Qt6::QOffscreenIntegrationPlugin)
        else()
            list(APPEND widget_test_environment
                "QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>")
        endif()
    endif()
    set_tests_properties(desktop_ui_test trend_components_test appsettings_smoketest PROPERTIES
        ENVIRONMENT "${widget_test_environment}")

    add_executable(keygenconfig_smoketest
        tests/keygenconfig_smoketest.cpp
        keygen/keygenconfig.cpp
    )

    set_target_properties(keygenconfig_smoketest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    )

    target_include_directories(keygenconfig_smoketest PRIVATE
        ${CMAKE_SOURCE_DIR}
    )

    target_link_libraries(keygenconfig_smoketest PRIVATE
        Qt6::Core
        Qt6::Network
    )

    add_test(NAME keygenconfig_smoketest COMMAND keygenconfig_smoketest)

    add_executable(keycaps_smoketest
        tests/keycaps_smoketest.cpp
        crypto/bigint.cpp
        crypto/mini-gmp.c
        crypto/qrsaencryption.cpp
        keygen/encrypt.cpp
        keygen/keygen.cpp
        keygen/keygenconfig.cpp
    )

    set_target_properties(keycaps_smoketest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    )

    target_include_directories(keycaps_smoketest PRIVATE
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/crypto
        ${CMAKE_SOURCE_DIR}/keygen
        ${APP_OUTPUT_DIR}/generated
    )

    target_link_libraries(keycaps_smoketest PRIVATE
        Qt6::Core
        Qt6::Network
    )

    add_dependencies(keycaps_smoketest generate_activation_key_headers)
    add_test(NAME keycaps_smoketest COMMAND keycaps_smoketest)
endif()






