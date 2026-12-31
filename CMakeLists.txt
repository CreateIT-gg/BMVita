cmake_minimum_required(VERSION 3.16)
option(BMVITA_HOST "Build offline host tests instead of a Vita VPK" OFF)
option(BMVITA_PREVIEW "Include the SDL2 development preview" OFF)
option(BMVITA_CAPTURES "Include the PNG capture tool" OFF)
if(NOT BMVITA_HOST AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    if(NOT DEFINED ENV{VITASDK})
        message(FATAL_ERROR "Set VITASDK or configure with -DBMVITA_HOST=ON")
    endif()
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE FILEPATH "Vita toolchain")
endif()
project(BMVita VERSION 0.3.2 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(DASHBOARD src/dashboard.cpp src/instruments.cpp src/paint.cpp src/garage.cpp src/vehicle.cpp src/shift.cpp
              src/telemetry.cpp src/transport.cpp src/settings.cpp src/console.cpp)
add_compile_options(-Wall -Wextra -fno-exceptions -fno-rtti)
include_directories(src)

if(BMVITA_HOST)
    include(CTest)
    add_library(dashboard STATIC ${DASHBOARD})
    add_executable(telemetry_test tests/telemetry_test.cpp src/telemetry.cpp)
    add_executable(transport_test tests/transport_test.cpp ${DASHBOARD})
    target_compile_definitions(transport_test PRIVATE BM_TRANSPORT_TEST)
    add_executable(settings_test tests/settings_test.cpp src/settings.cpp)
    add_executable(dashboard_test tests/dashboard_test.cpp)
    target_link_libraries(dashboard_test PRIVATE dashboard)
    add_executable(shift_test tests/shift_test.cpp src/shift.cpp src/paint.cpp)
    add_executable(vehicle_test tests/vehicle_test.cpp src/vehicle.cpp)
    foreach(suite telemetry transport settings dashboard shift vehicle)
        target_compile_options(${suite}_test PRIVATE -UNDEBUG)
        add_test(NAME ${suite} COMMAND ${suite}_test WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    endforeach()
    if(BMVITA_PREVIEW)
        find_package(SDL2 REQUIRED)
        add_executable(preview tools/preview.cpp)
        target_link_libraries(preview PRIVATE dashboard SDL2::SDL2)
    endif()
    if(BMVITA_CAPTURES)
        find_package(PNG REQUIRED)
        add_executable(capture tools/capture.cpp)
        target_link_libraries(capture PRIVATE dashboard PNG::PNG)
        add_executable(record tools/record.cpp)
        target_link_libraries(record PRIVATE dashboard)
    endif()
else()
    include("${VITASDK}/share/vita.cmake" REQUIRED)
    add_executable(bmvita src/main.cpp ${DASHBOARD})
    # Reserve room for the module data appended by vita-elf-create.
    target_link_options(bmvita PRIVATE -Wl,--defsym=__sce_headroom=0x1000)
    target_compile_options(bmvita PRIVATE -O3 -ffunction-sections -fdata-sections)
    target_link_libraries(bmvita PRIVATE
        SceDisplay_stub SceCtrl_stub SceTouch_stub SceSysmem_stub SceIofilemgr_stub
        SceProcessmgr_stub SceKernelThreadMgr_stub SceNet_stub SceNetCtl_stub SceNetPs_stub SceSysmodule_stub
        SceAppMgr_stub m)
    vita_create_self(eboot.bin bmvita)
    # Keep the identity fixed. SDK versions differ in the content ID they fill in,
    # and VitaShell passes it to the system installer, so updates must match.
    set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -s CONTENT_ID=HB0001-BMVITA001_00-0000000000000000")
    vita_create_vpk(BMVita-${PROJECT_VERSION}.vpk BMVITA001 eboot.bin
        VERSION "00.32" NAME "BMVita"
        FILE assets/icon0.png sce_sys/icon0.png
        FILE assets/bg.png sce_sys/livearea/contents/bg.png
        FILE assets/startup.png sce_sys/livearea/contents/startup.png
        FILE assets/template.xml sce_sys/livearea/contents/template.xml
        FILE assets/Barlow-SemiBold.ttf assets/Barlow-SemiBold.ttf
        FILE assets/BarlowCondensed-Bold.ttf assets/BarlowCondensed-Bold.ttf
        FILE assets/barlow-OFL.txt assets/barlow-OFL.txt
        FILE assets/barlowcondensed-OFL.txt assets/barlowcondensed-OFL.txt
        FILE assets/cars.bin assets/cars.bin)
endif()
