#include "utilsKernel.h"
#include <utils/utils.h>
#include <pthread.h>
#include <string.h>

t_log* logger_kernel;
t_log* logger_obligatorio_kernel;
t_config* config_kernel;

char* ip_memoria;
char* puerto_memoria;
char* puerto_escucha_dispatch;
char* puerto_escucha_interrupt;
char* puerto_escucha_io;
char* algoritmo_planificacion;
char* algoritmo_cola_new;
double alfa;
int tiempo_suspension;
char* log_level;

int fd_conexion_memoria;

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

void servidor_dispatch() {
    int socket_dispatch = iniciar_servidor("0.0.0.0", puerto_escucha_dispatch);
    log_info(logger_kernel, "Servidor Dispatch escuchando en %s", puerto_escucha_dispatch);
    esperar_cliente(socket_dispatch, logger_kernel, "DISPATCH");
}

void servidor_interrupt() {
    int socket_interrupt = iniciar_servidor("0.0.0.0", puerto_escucha_interrupt);
    log_info(logger_kernel, "Servidor Interrupt escuchando en %s", puerto_escucha_interrupt);
    esperar_cliente(socket_interrupt, logger_kernel, "INTERRUPT");
}

void servidor_io() {
    int socket_io = iniciar_servidor("0.0.0.0", puerto_escucha_io);
    log_info(logger_kernel, "Servidor IO escuchando en %s", puerto_escucha_io);
    esperar_cliente(socket_io, logger_kernel, "IO");
}

void conectar_memoria() {
    fd_conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_kernel, "CANAL MEMORIA");
    enviar_handshake_kernel(3, fd_conexion_memoria);
}

void enviar_handshake_kernel(int respuestaEsperada, int fd_conexion) {
    int handshake = 1;
    send(fd_conexion, &handshake, sizeof(int), 0);

    int respuesta = 0;
    recv(fd_conexion, &respuesta, sizeof(int), MSG_WAITALL);

    if (respuesta != respuestaEsperada) {
        log_error(logger_kernel, " Handshake fallido. Esperado: %d, Recibido: %d", respuestaEsperada, respuesta);
        return;
    }

    log_info(logger_kernel, "Handshake exitoso con módulo externo.");
}

void terminar_programa() {
    liberar_conexion(fd_conexion_memoria);
    log_destroy(logger_kernel);
    log_destroy(logger_obligatorio_kernel);
    config_destroy(config_kernel);
}
