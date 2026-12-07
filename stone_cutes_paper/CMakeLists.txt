# Подпроект: игра "Камень-ножницы-бумага" на двух соединениях
project(rock_paper_scissors)

add_executable(rps_server
    server.cpp
)

add_executable(rps_client
    client.cpp
)
