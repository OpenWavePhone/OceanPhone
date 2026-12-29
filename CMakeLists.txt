cmake_minimum_required(VERSION 3.21)
project(OceanPhone VERSION 0.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(CMAKE_CROSSCOMPILING)
    find_package(Qt6 6.10 REQUIRED COMPONENTS Quick QuickControls2 Svg Network DBus)
    qt_standard_project_setup(REQUIRES 6.10)
    qt_add_executable(appOceanPhone main.cpp CallHistory.cpp CallHistory.h DialNumber.cpp DialNumber.h
        Telephony.cpp Telephony.h Radio.h HalfRadio.cpp HalfRadio.h)
    qt_add_qml_module(appOceanPhone
        URI OceanPhone VERSION 1.0
        QML_FILES Main.qml PhoneKey.qml RecentList.qml AppCover.qml
        RESOURCES assets/icon.svg assets/handset.svg assets/erase.svg
            assets/call-in.svg assets/call-out.svg assets/call-missed.svg)
    find_package(OpenWaveSDK REQUIRED COMPONENTS Fonts Theme Application Applications Wallpaper Half)
    target_link_libraries(appOceanPhone PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Svg Qt6::Network Qt6::DBus
        OpenWave::Fonts OpenWave::Theme OpenWave::Application OpenWave::Applications OpenWave::Wallpaper
        OpenWave::Half)
    include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/OpenWaveBundle.cmake")
    openwave_install_bundle(appOceanPhone com.openwave.phone SYSTEM)
    install(FILES assets/icon.svg DESTINATION /System/Applications/com.openwave.phone/share/icons)
    install(DIRECTORY sounds/ DESTINATION /System/Sounds OPTIONAL)
    set_target_properties(appOceanPhone PROPERTIES OUTPUT_NAME ocean-phone)
else()
    include(CTest)
    if(BUILD_TESTING)
        find_package(Qt6 6.10 REQUIRED COMPONENTS Core Test)
        qt_standard_project_setup(REQUIRES 6.10)
        qt_add_executable(phone-number-tests tests/tst_number.cpp DialNumber.cpp DialNumber.h)
        qt_add_executable(phone-telephony-tests tests/tst_telephony.cpp tests/FakeRadio.h Radio.h
            Telephony.cpp Telephony.h)
        qt_add_executable(phone-history-tests tests/tst_history.cpp tests/FakeRadio.h Radio.h
            CallHistory.cpp CallHistory.h DialNumber.cpp DialNumber.h)
        qt_add_executable(phone-ringer-tests tests/tst_ringer.cpp tests/FakeRadio.h Radio.h Ringer.cpp Ringer.h)
        foreach(test_target phone-number-tests phone-telephony-tests phone-history-tests phone-ringer-tests)
            target_include_directories(${test_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
            target_compile_options(${test_target} PRIVATE -Wall -Wextra -Werror)
            target_link_libraries(${test_target} PRIVATE Qt6::Core Qt6::Test)
        endforeach()
        add_test(NAME phone-number COMMAND phone-number-tests)
        add_test(NAME phone-telephony COMMAND phone-telephony-tests)
        add_test(NAME phone-history COMMAND phone-history-tests)
        add_test(NAME phone-ringer COMMAND phone-ringer-tests)
    endif()
endif()
