cmake_minimum_required(VERSION 3.10)
project(project)
set(CMAKE_CXX_STANDARD 11)

aux_source_directory(${PROJECT_SOURCE_DIR}/src SRCLIST)
include_directories(${PROJECT_SOURCE_DIR}/include)


find_package(SQLite3 REQUIRED)

find_package(OpenSSL REQUIRED)

find_path(ARGON2_INCLUDE_DIR
    NAMES argon2.h
    REQUIRED
)

find_library(ARGON2_LIBRARY
    NAMES argon2
    REQUIRED
)

add_library(argon2::argon2 UNKNOWN IMPORTED)

set_target_properties(argon2::argon2 PROPERTIES
    IMPORTED_LOCATION "${ARGON2_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${ARGON2_INCLUDE_DIR}"
)


add_executable(${PROJECT_NAME} ${SRCLIST})


add_subdirectory(external/qinmo_net)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        qinmo_net
        OpenSSL::Crypto
        argon2::argon2
        SQLite::SQLite3
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ./external/nlohmann
)

target_compile_definitions(${PROJECT_NAME}
    PRIVATE
        QINMO_LOG_LEVEL=0
        QINMO_LOG_OUTPUT_MODEL=2
        QINMO_LOG_PATH="qinmoLogs/qinmo.log"
)
target_compile_definitions(qinmo_net
    PRIVATE
        QINMO_LOG_LEVEL=0
        QINMO_LOG_OUTPUT_MODEL=2
        QINMO_LOG_PATH="qinmoLogs/qinmo.log"
)