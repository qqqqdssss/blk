cmake_minimum_required(VERSION 3.18)

project(BLK360G2Sample-DownloadPCAndImagesDuringMeasurement)

    if (NOT TARGET BLK360G2Sample-Common)
       message(FATAL_ERROR "Use the CmakeList in root samples folder")
    endif()

    find_package(BLK360G2 CONFIG REQUIRED)

    add_executable(BLK360G2Sample-DownloadPCAndImagesDuringMeasurement DownloadPCAndImagesDuringMeasurement.cpp)

    target_link_libraries(BLK360G2Sample-DownloadPCAndImagesDuringMeasurement
        PRIVATE
            BLK360G2
            BLK360G2Sample-Common)

    set_property(TARGET BLK360G2Sample-DownloadPCAndImagesDuringMeasurement PROPERTY CXX_STANDARD 17)

    add_custom_command(TARGET BLK360G2Sample-DownloadPCAndImagesDuringMeasurement
        POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:BLK360G2> $<TARGET_FILE_DIR:BLK360G2Sample-DownloadPCAndImagesDuringMeasurement>
    )
