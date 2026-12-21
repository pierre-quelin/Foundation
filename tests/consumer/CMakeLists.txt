cmake_minimum_required(VERSION 3.25)
project(FoundationConsumerTest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Foundation REQUIRED)

add_executable(consumer_test main.cpp)
target_link_libraries(consumer_test PRIVATE Foundation::foundation)
