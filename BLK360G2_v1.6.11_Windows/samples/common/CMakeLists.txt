cmake_minimum_required(VERSION 3.18)

project(BLK360G2Sample-Common)

    find_package(BLK360G2 CONFIG REQUIRED)

    add_library(BLK360G2Sample-Common
        STATIC
            interface/UuidUtils.hpp
            src/UuidUtils.cpp
            interface/PrintUtils.hpp
            src/PrintUtils.cpp
            interface/ImageUtils.hpp
            src/ImageUtils.cpp
            interface/PointcloudUtils.hpp
            src/PointcloudUtils.cpp
            src/EXR.hxx
    )

    target_include_directories(BLK360G2Sample-Common
        PRIVATE
            src
        PUBLIC
            interface
    )

    target_link_libraries(BLK360G2Sample-Common
        PUBLIC
            BLK360G2)

    set_property(TARGET BLK360G2Sample-Common
        PROPERTY
            CXX_STANDARD 17)
