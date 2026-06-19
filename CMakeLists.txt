cmake_minimum_required(VERSION 3.14)

project(MessagePushQueue
    VERSION 1.0.0
    DESCRIPTION "A thread-safe message push queue implementation"
    LANGUAGES CXX
)

# Set C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Collect all source files
set(SOURCES
    main.cpp
)

# Collect all header files (for IDE support)
set(HEADERS
    MessagePushQueue.hpp
    ThreadSafeList.hpp
    ThreadSafeList_test.hpp
)

# Create executable
add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

# Include directories (current source dir for headers)
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Compiler warnings (platform-specific)
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE
        /W4          # Warning level 4
        /WX          # Treat warnings as errors
        /permissive- # Strict conformance mode
        /EHsc        # Exception handling model
    )
else()
    target_compile_options(${PROJECT_NAME} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )
endif()

# Enable threading support
find_package(Threads REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE
    Threads::Threads
)

# Optional: Set output directory
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Optional: Install target
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION bin
)