cmake_minimum_required(VERSION 3.15)
project(game_server CXX)

set(CMAKE_CXX_STANDARD 14)  # изменённая строка
set(CMAKE_CXX_STANDARD_REQUIRED ON)  # изменённая строка

find_package(Boost REQUIRED COMPONENTS json)

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

add_executable(game_server
    map_json/main.cpp
    map_json/http_server.cpp
    map_json/http_server.h
    map_json/sdk.h
    map_json/model.h
    map_json/model.cpp
    map_json/tagged.h
    map_json/boost_json.cpp
    map_json/json_loader.h
    map_json/json_loader.cpp
    map_json/request_handler.cpp
    map_json/request_handler.h
)

target_link_libraries(game_server PRIVATE
    Boost::json
    Threads::Threads
)
