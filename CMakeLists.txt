cmake_minimum_required(VERSION 3.21)
project(OceanPhone VERSION 0.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(CMAKE_CROSSCOMPILING)
    find_package(Qt6 6.10 REQUIRED COMPONENTS Quick QuickControls2 Svg Network DBus)
    qt_standard_project_setup(REQUIRES 6.10)
    find_package(OpenWaveSDK REQUIRED COMPONENTS Fonts Theme Application Applications Wallpaper Half Contacts)

    # The same pages for the app and for the test of its window
    function(ocean_phone_program target)
        qt_add_executable(${target} ${ARGN} CallHistory.cpp CallHistory.h DialNumber.cpp DialNumber.h
            Telephony.cpp Telephony.h Radio.h)
        qt_add_qml_module(${target}
            URI OceanPhone VERSION 1.0
            OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${target}-module/OceanPhone"
            QML_FILES Main.qml PhoneKey.qml RecentList.qml People.qml AppCover.qml
            RESOURCES assets/icon.svg assets/handset.svg assets/erase.svg
                assets/call-in.svg assets/call-out.svg assets/call-missed.svg)
        target_link_libraries(${target} PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Svg Qt6::Network Qt6::DBus
            OpenWave::Fonts OpenWave::Theme OpenWave::Application OpenWave::Applications OpenWave::Wallpaper
            OpenWave::Half)
    endfunction()

    ocean_phone_program(appOceanPhone main.cpp HalfRadio.cpp HalfRadio.h Links.h)
    include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/OpenWaveBundle.cmake")
    openwave_install_bundle(appOceanPhone com.openwave.phone SYSTEM)
    install(FILES assets/icon.svg DESTINATION /System/Applications/com.openwave.phone/share/icons)
    install(DIRECTORY sounds/ DESTINATION /System/Sounds OPTIONAL)
    set_target_properties(appOceanPhone PROPERTIES OUTPUT_NAME ocean-phone)

    # It needs the SDK's contacts library in the mode for tests, and OpenWave OS's contacts service.
    option(OCEAN_PHONE_WINDOW_TEST "Build the test that taps in the app's window" OFF)
    if(OCEAN_PHONE_WINDOW_TEST)
        find_package(Qt6 6.10 REQUIRED COMPONENTS Test)
        find_package(OpenWaveSDK REQUIRED COMPONENTS Permissions Identity)
        set(sdk "${CMAKE_CURRENT_SOURCE_DIR}/../../userspace/sdk")
        set(library "${sdk}/libopenwave-contacts")
        ocean_phone_program(phone-window-test tests/tst_window.cpp tests/FakeRadio.h
            "${library}/Contacts.cpp" "${library}/Contacts.h" "${library}/ContactsOrder.cpp" "${library}/ContactsOrder.h")
        target_compile_definitions(phone-window-test PRIVATE OPENWAVE_CONTACTS_TESTING)
        target_compile_options(phone-window-test PRIVATE -Wall -Wextra)
        target_include_directories(phone-window-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${library}"
            "${sdk}/libopenwave-permissions" "${sdk}/libopenwave-identity" "${CMAKE_SYSROOT}/usr/include/glib-2.0"
            "${CMAKE_SYSROOT}/usr/lib64/glib-2.0/include" "${CMAKE_SYSROOT}/usr/include/gio-unix-2.0")
        target_link_libraries(phone-window-test PRIVATE Qt6::Test OpenWave::Permissions OpenWave::Identity
            gio-2.0 gobject-2.0 glib-2.0)
    endif()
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
