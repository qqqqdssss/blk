cmake_minimum_required(VERSION 3.18)

project(BLK360G2Sample-VisTrajectory)

    if (NOT TARGET BLK360G2Sample-Common)
       message(FATAL_ERROR "Use the CmakeList in root samples folder")
    endif()

    find_package(BLK360G2 CONFIG REQUIRED)
    find_package(Threads REQUIRED)

    add_executable(BLK360G2Sample-VisTrajectory VisTrajectory.cpp)

    target_link_libraries(BLK360G2Sample-VisTrajectory
        PRIVATE
            BLK360G2
            BLK360G2Sample-Common
            Threads::Threads)

    set_property(TARGET BLK360G2Sample-VisTrajectory PROPERTY CXX_STANDARD 14)

    add_custom_command(TARGET BLK360G2Sample-VisTrajectory
        POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:BLK360G2> $<TARGET_FILE_DIR:BLK360G2Sample-VisTrajectory>
    )
