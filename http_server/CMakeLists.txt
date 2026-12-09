add_executable(http_server server.cpp)

if (WIN32)
    target_link_libraries(http_server PRIVATE ws2_32)
endif()
