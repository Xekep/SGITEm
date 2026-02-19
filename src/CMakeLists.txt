cmake_minimum_required(VERSION 3.21)

project(calibrate-sgitem LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()
set(APP_OUTPUT_DIR "${CMAKE_SOURCE_DIR}/build")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${APP_OUTPUT_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG "${APP_OUTPUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE "${APP_OUTPUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_DEBUG "${APP_OUTPUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${APP_OUTPUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_DEBUG "${APP_OUTPUT_DIR}")

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Widgets OpenGLWidgets SerialPort Network Svg)

set(VERSION_MAJOR 4)
set(VERSION_MINOR 0)
set(VERSION_MICRO 0)
set(BUILD_NUMBER_FILE "${CMAKE_SOURCE_DIR}/.state/build.txt")
set(VERSION_HEADER "${APP_OUTPUT_DIR}/generated/build_version.h")
set(INCREMENT_SCRIPT "${CMAKE_SOURCE_DIR}/tools/increment_build.cmake")

execute_process(
    COMMAND ${CMAKE_COMMAND}
    -DBUILD_NUMBER_FILE=${BUILD_NUMBER_FILE}
    -DVERSION_MAJOR=${VERSION_MAJOR}
    -DVERSION_MINOR=${VERSION_MINOR}
    -DVERSION_MICRO=${VERSION_MICRO}
    -DOUTPUT_HEADER=${VERSION_HEADER}
    -DINCREMENT=0
    -P ${INCREMENT_SCRIPT}
)

add_custom_target(increment_version ALL
    COMMAND ${CMAKE_COMMAND}
            -DBUILD_NUMBER_FILE=${BUILD_NUMBER_FILE}
            -DVERSION_MAJOR=${VERSION_MAJOR}
            -DVERSION_MINOR=${VERSION_MINOR}
            -DVERSION_MICRO=${VERSION_MICRO}
            -DOUTPUT_HEADER=${VERSION_HEADER}
            -DINCREMENT=1
            -P ${INCREMENT_SCRIPT}
    BYPRODUCTS ${VERSION_HEADER}
    COMMENT "Increment build version"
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

set(SGITEM_SOURCES
    crypto/bigint.cpp
    crypto/mini-gmp.c
    crypto/qrsaencryption.cpp
    main.cpp
    app/ui/mainwindow.cpp
    app/ui/settingswindow.cpp
    app/core/settings.cpp
    app/ui/loadingwindow.cpp
    app/ui/progresswindow.cpp
    app/ui/enteringkeycode.cpp
    app/ui/activatewindow.cpp
    app/core/activate.cpp
    app/core/chart.cpp
    device/serialport.cpp
    device/devicesession.cpp
    device/devicebackend.cpp
    device/threadeddevicesession.cpp
    workflow/workflowcontroller.cpp
    protocol/sgitemprotocol.cpp
    protocol/modbusencrypt.cpp
    protocol/modbusprotocol.cpp
    protocol/legacyprotocol.cpp
    app/ui/aboutwindow.cpp
    app/ui/trend/trendwindow.cpp
    app/ui/systeminfo/systeminfowindow.cpp
    app/ui/controllers/devicepollingcontroller.cpp
    app/ui/controllers/operationqueuecontroller.cpp
    app/ui/presenters/settingspresenter.cpp
    app/ui/presenters/pollingpresenter.cpp
    app/ui/presenters/writeoperationspresenter.cpp
    app/ui/presenters/operationqueuepresenter.cpp
    app/ui/presenters/systeminfotablepresenter.cpp
    app/ui/presenters/tablerowstatepresenter.cpp
    app/ui/presenters/devicecontextmenupresenter.cpp
    app/ui/presenters/devicetablepresenter.cpp
    app/ui/presenters/primarysettingswritepresenter.cpp
    app/ui/presenters/primarysettingsreadpresenter.cpp
    protocol/protocolcodec.cpp
)

set(SGITEM_HEADERS
    domain/sgitem.h
    crypto/bigint.h
    crypto/mini-gmp.h
    crypto/minigmp_global.h
    crypto/qrsaencryption.h
    domain/fixed.h
    app/ui/mainwindow.h
    app/ui/settingswindow.h
    app/core/settings.h
    app/ui/loadingwindow.h
    app/ui/progresswindow.h
    app/ui/enteringkeycode.h
    app/ui/activatewindow.h
    app/core/activate.h
    app/core/chart.h
    device/serialport.h
    device/devicesession.h
    device/devicebackend.h
    device/threadeddevicesession.h
    workflow/workflowcontroller.h
    workflow/workflowtypes.h
    device/port.h
    domain/sgitemdata.h
    protocol/sgitemprotocol.h
    protocol/modbusencrypt.h
    protocol/modbusprotocol.h
    protocol/legacyprotocol.h
    app/ui/aboutwindow.h
    app/ui/trend/trendwindow.h
    app/ui/systeminfo/systeminfowindow.h
    app/ui/controllers/devicepollingcontroller.h
    app/ui/controllers/operationqueuecontroller.h
    app/ui/presenters/settingspresenter.h
    app/ui/presenters/pollingpresenter.h
    app/ui/presenters/writeoperationspresenter.h
    app/ui/presenters/operationqueuepresenter.h
    app/ui/presenters/systeminfotablepresenter.h
    app/ui/presenters/tablerowstatepresenter.h
    app/ui/presenters/devicecontextmenupresenter.h
    app/ui/presenters/devicetablepresenter.h
    app/ui/presenters/primarysettingswritepresenter.h
    app/ui/presenters/primarysettingsreadpresenter.h
    app/ui/theme.h
    protocol/protocolcodec.h
)

set(SGITEM_FORMS
    app/ui/mainwindow.ui
    app/ui/settingswindow.ui
    app/ui/loadingwindow.ui
    app/ui/progresswindow.ui
    app/ui/enteringkeycode.ui
    app/ui/activatewindow.ui
    app/ui/aboutwindow.ui
)

set(SGITEM_PLATFORM_SOURCES)
if(WIN32)
    list(APPEND SGITEM_PLATFORM_SOURCES resources/SGITEM_resource.rc)
endif()

qt_add_executable(SGITEM WIN32
    ${SGITEM_SOURCES}
    ${SGITEM_HEADERS}
    ${SGITEM_FORMS}
    resources/res.qrc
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

target_link_libraries(SGITEM PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::SerialPort
    Qt6::Network
    Qt6::Svg
)

add_dependencies(SGITEM increment_version)
enable_qt_deploy(SGITEM)

add_subdirectory(keygen)

