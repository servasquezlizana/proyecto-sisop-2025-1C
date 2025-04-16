#ifndef UTILS_KERNEL_H_
#define UTILS_KERNEL_H_

#include <commons/log.h>
#include <commons/config.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>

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

void iniciar_parametros_globales();
void servidor_dispatch();
void servidor_interrupt();
void servidor_io();
void conectar_memoria();
void enviar_handshake_kernel(int esperado, int socket, const char* nombre_canal);
void terminar_programa();

#endif /* UTILS_KERNEL_H_ */
