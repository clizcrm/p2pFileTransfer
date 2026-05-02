cmake_minimum_required(VERSION 3.16)
project(p2pFileTransfer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_executable(p2pFileTransfer
    main.cpp
    mainwindow.cpp
    mainwindow.h
    udpdiscovery.cpp
    udpdiscovery.h
    filetransfer.cpp
    filetransfer.h
)

target_link_libraries(p2pFileTransfer PRIVATE Qt6::Widgets Qt6::Network)
