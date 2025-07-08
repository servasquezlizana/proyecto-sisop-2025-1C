#include "utilsMemoria.h"

config_memoria inicializarConfiguracionMemoria(){
    // creo el config
    t_config* memoria_config = config_create("./memoria.config");
    config_memoria config_data_memoria;

    //inicializo las variables de config
    config_data_memoria.PUERTO_ESCUCHA = config_get_int_value(memoria_config, "PUERTO_ESCUCHA");
    config_data_memoria.TAM_MEMORIA = config_get_int_value(memoria_config, "TAM_MEMORIA");
    config_data_memoria.TAM_PAGINA = config_get_int_value(memoria_config, "TAM_PAGINA");
    config_data_memoria.ENTRADAS_POR_TABLA = config_get_int_value(memoria_config, "ENTRADAS_POR_TABLA");
    config_data_memoria.CANTIDAD_NIVELES = config_get_int_value(memoria_config, "CANTIDAD_NIVELES");
    config_data_memoria.RETARDO_MEMORIA = config_get_int_value(memoria_config, "RETARDO_MEMORIA");
    config_data_memoria.PATH_SWAPFILE = strdup(config_get_string_value(memoria_config, "PATH_SWAPFILE"));
    config_data_memoria.RETARDO_SWAP = config_get_int_value(memoria_config, "RETARDO_SWAP");
    config_data_memoria.LOG_LEVEL = strdup(config_get_string_value(memoria_config, "LOG_LEVEL"));
    config_data_memoria.DUMP_PATH = strdup(config_get_string_value(memoria_config, "DUMP_PATH"));
    
    config_destroy(memoria_config);

    return config_data_memoria;
};

int iniciarServidorMemoria(int puerto)
{

    int socket_servidor;

    struct addrinfo hints, *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, string_itoa(puerto), &hints, &servinfo);

    // Creamos el socket de escucha del servidor

    socket_servidor = socket(   servinfo->ai_family,
                                servinfo->ai_socktype,
                                servinfo->ai_protocol);

    // Asociamos el socket a un puerto

    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

    // Escuchamos las conexiones entrantes

    listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(servinfo);

    printf("Memoria lista para recibir Cliente\n");

    return socket_servidor;
}


void handshake_recibidos(int respuesta_recibida, int cliente){
    int respuesta = 0;
    int handshake = 3;
    
    recv(cliente, &respuesta, sizeof(int), MSG_WAITALL);

    if (respuesta != respuesta_recibida) { // comparo lo recibido con lo esperado
        handshake = -1; // -1 si hay error
        send(cliente,&handshake, sizeof(int), 0);
        close(cliente);
        perror("Error en el Handshake \n");
        return;
        // cerrar el programa
    }

    send(cliente,&handshake, sizeof(int), 0);
    printf("Hanshake finalizado \n");
}

<<<<<<< HEAD
=======

>>>>>>> kernel
