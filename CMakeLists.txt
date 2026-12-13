cmake_minimum_required(VERSION 3.12)
project(MarketMakingModelLgn)

set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0 -fno-inline")

# Find required packages
find_package(OpenSSL REQUIRED)
if(POLICY CMP0167)
  cmake_policy(SET CMP0167 NEW)
endif()
find_package(Boost 1.66 REQUIRED COMPONENTS thread chrono)
find_package(nlohmann_json 3.2.0 REQUIRED)
find_package(CURL REQUIRED)

# Include directories
include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${Boost_INCLUDE_DIRS}
    ${OPENSSL_INCLUDE_DIR}
    ${CURL_INCLUDE_DIRS}
)

# Collect common sources (excluding entry point)
file(GLOB SOURCES "${CMAKE_SOURCE_DIR}/src/*.cpp")
# list(REMOVE_ITEM SOURCES "${CMAKE_SOURCE_DIR}/src/main.cpp")
list(REMOVE_ITEM SOURCES "${CMAKE_SOURCE_DIR}/src/main_lgn.cpp")

# Shared library for ModelLgn and base Model/writer/IPC code
add_library(MarketMakingLib ${SOURCES})

target_link_libraries(MarketMakingLib
    ${Boost_LIBRARIES}
    ${OPENSSL_LIBRARIES}
    ${CURL_LIBRARIES}
    pthread
    ssl
    crypto
)

# ModelLgn executable only
add_executable(model_lgn src/main_lgn.cpp)
target_link_libraries(model_lgn MarketMakingLib)