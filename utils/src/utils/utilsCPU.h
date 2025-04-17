#ifndef UTILSCPU_H_
#define UTILSCPU_H_

#include <utils/utils.h>

/* Variables de comunicaciones*/
int fd_conexion_server_dispatch;
int fd_conexion_server_interrupt;
int fd_conexion_server_memoria;

/* Variables config*/
char * ip_memoria;
char * puerto_memoria;

char * ip_kernel;
char * puerto_escucha_dispatch;
char * puerto_escucha_interrupt;

char * entradas_tlb;
char * reemplazo_tlb;

char * entradas_cache;
char * reemplazo_cache;
char * retardo_cache;

char * log_level;

t_log* logger_cpu;
t_log* logger_obligatorio_cpu;
t_config* config_cpu;

void iniciar_parametros_globales();
void iniciar_conexion_modulos();
void enviarHandshake_CPU(int respuestaEsperada, int fd_conexion);
void canal_dispatch();
void canal_interrupt();
void canal_memoria();
void terminar_programa();

#endif /* UTILSCPU_H_ */