#include <stdio.h>
#include <pthread.h>
#include <utils/utils.h> 
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utilsKernel.h>

t_log* logger_kernel;
t_config* config;

typedef struct {
    char* IP_MEMORIA;
    char* PUERTO_MEMORIA;
    char* IP_KERNEL;
    char* PUERTO_KERNEL_DISPATCH;
    char* PUERTO_KERNEL_INTERRUPT;
    char* LOG_LEVEL;
} config_kernel;

// Carga del archivo de configuración
config_kernel cargar_config_kernel() {
    config = config_create("./kernel.config");
    config_kernel cfg;

    cfg.IP_MEMORIA = config_get_string_value(config, "IP_MEMORIA");
    cfg.PUERTO_MEMORIA = config_get_string_value(config, "PUERTO_MEMORIA");
    cfg.IP_KERNEL = config_get_string_value(config, "IP_KERNEL");
    cfg.PUERTO_KERNEL_DISPATCH = config_get_string_value(config, "PUERTO_KERNEL_DISPATCH");
    cfg.PUERTO_KERNEL_INTERRUPT = config_get_string_value(config, "PUERTO_KERNEL_INTERRUPT");
    cfg.LOG_LEVEL = config_get_string_value(config, "LOG_LEVEL");

    return cfg;
}

void* atender_dispatch(void* ptr_socket) {
    int server_dispatch = *(int*)ptr_socket;
    int cliente_cpu_dispatch = esperar_cliente(server_dispatch, logger_kernel);

    handshake_recibidos(2, cliente_cpu_dispatch);  // CPU
    log_info(logger_kernel, "Conexión recibida en DISPATCH de CPU: socket %d", cliente_cpu_dispatch);

    return NULL;
}

void* atender_interrupt(void* ptr_socket) {
    int server_interrupt = *(int*)ptr_socket;
    int cliente_cpu_interrupt = esperar_cliente(server_interrupt, logger_kernel);

    handshake_recibidos(2, cliente_cpu_interrupt);  // CPU
    log_info(logger_kernel, "Conexión recibida en INTERRUPT de CPU: socket %d", cliente_cpu_interrupt);

    return NULL;
}

// Envía el código de handshake (como int)
void enviar_handshake(int socket, int codigo_modulo) {
    send(socket, &codigo_modulo, sizeof(int), 0);
}

// Recibe handshake esperado (y valida que sea correcto)
void handshake_recibidos(int codigo_esperado, int socket) {
    int codigo_recibido;
    int bytes_recibidos = recv(socket, &codigo_recibido, sizeof(int), MSG_WAITALL);

    if (bytes_recibidos <= 0) {
        log_error(logger_kernel, "Error en handshake: no se pudo recibir nada del socket %d", socket);
        close(socket);
        exit(EXIT_FAILURE);
    }

    if (codigo_recibido != codigo_esperado) {
        log_error(logger_kernel, "Handshake inválido. Esperado %d, recibido %d", codigo_esperado, codigo_recibido);
        close(socket);
        exit(EXIT_FAILURE);
    }

    log_info(logger_kernel, "Handshake exitoso con código %d en socket %d", codigo_recibido, socket);
}

int main() {
    config_kernel config = cargar_config_kernel();

    t_log_level log_level = log_level_from_string(config.LOG_LEVEL);
    logger_kernel = log_create("kernel.log", "KERNEL", 1, log_level);

    // Conexión cliente a Memoria
    int conexion_memoria = crear_conexion(config.IP_MEMORIA, config.PUERTO_MEMORIA, logger_kernel, NULL);
    if (conexion_memoria == -1) {
        log_error(logger_kernel, "Error al conectar con Memoria");
        return 1;
    }

    // Handshake: soy Kernel (1)
    enviar_handshake(conexion_memoria, 1);
    log_info(logger_kernel, "Conectado exitosamente a Memoria por socket %d", conexion_memoria);

    // Servidores para CPU DISPATCH e INTERRUPT
    int server_dispatch = iniciar_servidor(config.IP_KERNEL, config.PUERTO_KERNEL_DISPATCH, logger_kernel, NULL);
    int server_interrupt = iniciar_servidor(config.IP_KERNEL,config.PUERTO_KERNEL_INTERRUPT, logger_kernel, NULL);

    log_info(logger_kernel, "Kernel escuchando en DISPATCH (puerto %s) y INTERRUPT (puerto %s)", config.PUERTO_KERNEL_DISPATCH, config.PUERTO_KERNEL_INTERRUPT);

    pthread_t hilo_dispatch, hilo_interrupt;

    pthread_create(&hilo_dispatch, NULL, atender_dispatch, (void*)&server_dispatch);
    pthread_create(&hilo_interrupt, NULL, atender_interrupt, (void*)&server_interrupt);

    pthread_join(hilo_dispatch, NULL);
    pthread_join(hilo_interrupt, NULL);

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
    recibirHandshake(2, 1, socket_cliente);
}

void servidor_interrupt() {
    int socket_servidor = iniciar_servidor_kernel(puerto_escucha_interrupt);
    int socket_cliente = esperar_cliente_kernel(socket_servidor, "INTERRUPT");
    recibirHandshake(5,1,socket_cliente);

}

void servidor_io() {
    int socket_servidor = iniciar_servidor_kernel(puerto_escucha_io);
    int socket_cliente = esperar_cliente_kernel(socket_servidor, "IO");
    recibirHandshake(4, 1, socket_cliente);
}

void conectar_memoria()
{
    int socket_servidor = crear_conexion(ip_memoria, puerto_memoria, logger_kernel, "MEMORIA");
    enviarHandshake(3, 1, socket_servidor);
}
/*
void conectar_memoriaa() {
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
}*/

void terminar_programa() {
    liberar_conexion(fd_conexion_memoria, logger_kernel);
    // Finalización
    log_info(logger_kernel, "Finalizando Kernel");
    log_destroy(logger_kernel);
    close(conexion_memoria);
    close(server_dispatch);
    close(server_interrupt);
    return 0;
}