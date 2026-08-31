cmake_minimum_required(VERSION 3.18)

project(BLK360G2Sample-ScanToLocal)

    find_package(BLK360G2 CONFIG REQUIRED)

    add_executable(BLK360G2Sample-ScanToLocal ScanToLocal.cpp)

    target_link_libraries(BLK360G2Sample-ScanToLocal PRIVATE BLK360G2)
    set_property(TARGET BLK360G2Sample-ScanToLocal PROPERTY CXX_STANDARD 17)

    add_custom_command(TARGET BLK360G2Sample-ScanToLocal
        POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:BLK360G2> $<TARGET_FILE_DIR:BLK360G2Sample-ScanToLocal>
    )
