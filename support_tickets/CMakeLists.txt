add_executable(ticket_server server.cpp)
add_executable(ticket_client client.cpp)

if (WIN32)
    target_link_libraries(ticket_server PRIVATE ws2_32)
    target_link_libraries(ticket_client PRIVATE ws2_32)
endif()
