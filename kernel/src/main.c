#include <utils/utilsKernel.h>
#include <utils/utils.h>

int main(int argc, char* argv[]) {
    iniciar_parametros_globales();
    void terminar_programa();
    return EXIT_SUCCESS;
}

void iniciar_parametros_globales() {
    config_kernel = config_create("./kernel.config");

    logger_kernel = log_create("kernel.log", "kernel", 1, LOG_LEVEL_INFO);
    logger_obligatorio_kernel = log_create("kernel_log_obligatorio.log", "kernel", 1, LOG_LEVEL_INFO);

    ip_memoria = config_get_string_value(config_kernel, "IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_kernel, "PUERTO_MEMORIA");

    puerto_escucha_dispatch = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_DISPATCH");
    puerto_escucha_interrupt = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_INTERRUPT");
    puerto_escucha_io = config_get_string_value(config_kernel, "PUERTO_ESCUCHA_IO");

    algoritmo_planificacion = config_get_string_value(config_kernel, "ALGORITMO_PLANIFICACION");
    algoritmo_cola_new = config_get_string_value(config_kernel, "ALGORITMO_COLA_NEW");
    alfa = config_get_double_value(config_kernel, "ALFA");
    tiempo_suspension = config_get_int_value(config_kernel, "TIEMPO_SUSPENSION");
    log_level = config_get_string_value(config_kernel, "LOG_LEVEL");

    pthread_t hilo_dispatch, hilo_interrupt, hilo_io, hilo_memoria;

    pthread_create(&hilo_dispatch, NULL, (void*)servidor_dispatch, NULL);
    pthread_create(&hilo_interrupt, NULL, (void*)servidor_interrupt, NULL);
    pthread_create(&hilo_io, NULL, (void*)servidor_io, NULL);
    pthread_create(&hilo_memoria, NULL, (void*)conectar_memoria, NULL);

    pthread_join(hilo_dispatch, NULL);
    pthread_join(hilo_interrupt, NULL);
    pthread_join(hilo_io, NULL);
    pthread_join(hilo_memoria, NULL);
}

int iniciar_servidor_kernel(const char* puerto) {
    struct addrinfo hints, *server_info;
    int socket_servidor;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, puerto, &hints, &server_info);

    socket_servidor = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);
    bind(socket_servidor, server_info->ai_addr, server_info->ai_addrlen);
    listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(server_info);
    return socket_servidor;
}

int esperar_cliente_kernel(int socket_servidor, const char* nombre_canal) {
    struct sockaddr_in dir_cliente;
    socklen_t tam_direccion = sizeof(struct sockaddr_in);
    int socket_cliente = accept(socket_servidor, (void*)&dir_cliente, &tam_direccion);

    if (socket_cliente != -1)
        log_info(logger_kernel, "Cliente conectado en canal %s", nombre_canal);
    else
        log_error(logger_kernel, "Error al aceptar cliente en canal %s", nombre_canal);

    return socket_cliente;
}

void servidor_dispatch() {
    int socket_servidor = iniciar_servidor_kernel(puerto_escucha_dispatch);
    int socket_cliente = esperar_cliente_kernel(socket_servidor, "DISPATCH");
    enviar_handshake_kernel(1, socket_cliente, "DISPATCH");
}

void servidor_interrupt() {
    int socket_servidor = iniciar_servidor_kernel(puerto_escucha_interrupt);
    int socket_cliente = esperar_cliente_kernel(socket_servidor, "INTERRUPT");
    enviar_handshake_kernel(5, socket_cliente, "INTERRUPT");
}

void servidor_io() {
    int socket_servidor = iniciar_servidor_kernel(puerto_escucha_io);
    int socket_cliente = esperar_cliente_kernel(socket_servidor, "IO");
    enviar_handshake_kernel(1, socket_cliente, "IO");
}

void conectar_memoria() {
    struct addrinfo hints, *server_info;
    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    getaddrinfo(ip_memoria, puerto_memoria, &hints, &server_info);

    fd_conexion_memoria = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);
    connect(fd_conexion_memoria, server_info->ai_addr, server_info->ai_addrlen);

    freeaddrinfo(server_info);

    int handshake = 1;
    send(fd_conexion_memoria, &handshake, sizeof(int), 0);

    int respuesta = 0;
    recv(fd_conexion_memoria, &respuesta, sizeof(int), MSG_WAITALL);

    if (respuesta == 3) {
        log_info(logger_kernel, "Handshake exitoso con MEMORIA");
    } else {
        log_error(logger_kernel, "Error en handshake con MEMORIA. Esperado: 3, Recibido: %d", respuesta);
    }
}

void enviar_handshake_kernel(int respuestaEsperada, int socket, const char* nombre_canal) {
    int handshake = 2;
    send(socket, &handshake, sizeof(int), 0);

    int respuesta = 0;
    recv(socket, &respuesta, sizeof(int), MSG_WAITALL);

    if (respuesta != respuestaEsperada) {
        log_error(logger_kernel, "Error en handshake con %s. Esperado: %d, Recibido: %d", nombre_canal, respuestaEsperada, respuesta);
        return;
    }

    log_info(logger_kernel, "Handshake exitoso con %s", nombre_canal);
}

void terminar_programa() {
    liberar_conexion(fd_conexion_memoria);
    log_destroy(logger_kernel);
    log_destroy(logger_obligatorio_kernel);
    config_destroy(config_kernel);
}

