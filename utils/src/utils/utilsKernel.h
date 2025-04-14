#ifndef UTILS_KERNEL_H_
#define UTILS_KERNEL_H_

#include <commons/log.h>
#include <commons/config.h>

// Loggers
extern t_log* logger_kernel;
extern t_log* logger_obligatorio_kernel;

// Configuración
extern t_config* config_kernel;
extern char* ip_memoria;
extern char* puerto_memoria;
extern char* puerto_escucha_dispatch;
extern char* puerto_escucha_interrupt;
extern char* puerto_escucha_io;
extern char* algoritmo_planificacion;
extern char* algoritmo_cola_new;
extern double alfa;
extern int tiempo_suspension;
extern char* log_level;

// Funciones principales
void iniciar_parametros_globales();
void terminar_programa();

// Funciones auxiliares
void conectar_memoria();
void servidor_dispatch();
void servidor_interrupt();
void servidor_io();
void enviar_handshake_kernel(int respuestaEsperada, int fd_conexion);

#endif /* UTILS_KERNEL_H_ */
