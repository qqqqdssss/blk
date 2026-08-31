cmake_minimum_required(VERSION 3.18)

project(BLK360G2Sample-ProcessFieldImages)

    if (NOT TARGET BLK360G2Sample-Common)
       message(FATAL_ERROR "Use the CmakeList in root samples folder")
    endif()

    find_package(BLK360G2 CONFIG REQUIRED)

    add_executable(BLK360G2Sample-ProcessFieldImages ProcessFieldImages.cpp)

    target_link_libraries(BLK360G2Sample-ProcessFieldImages
        PRIVATE
            BLK360G2
            BLK360G2Sample-Common)

    set_property(TARGET BLK360G2Sample-ProcessFieldImages PROPERTY CXX_STANDARD 17)

    add_custom_command(TARGET BLK360G2Sample-ProcessFieldImages
        POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:BLK360G2> $<TARGET_FILE_DIR:BLK360G2Sample-ProcessFieldImages>
    )
