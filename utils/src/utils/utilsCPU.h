#ifndef UTILSCPU_H_
#define UTILSCPU_H_

#include <utils/utils.h>

int fd_conexion_client_dispatch;
int fd_conexion_client_interrupt;
int fd_conexion_client_memoria;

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

#endif /* UTILSCPU_H_ */