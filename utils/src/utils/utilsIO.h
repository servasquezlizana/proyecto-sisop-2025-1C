#ifndef UTILSIO_H_
#define UTILSIO_H_

#include <utils/utils.h>

t_log* logger_io;
t_log* logger_obligatorio_io;
t_config* config_io;

int fd_conexion_server_kernel;

char* ip_kernel;
char* puerto_kernel;
char* log_level;

char* nombre;

void iniciar_parametros_globales();
void iniciar_conexion_kernel();
void* canal_kernel(void* arg);
void* ciclo_peticion_kernel(void* arg);
bool peticion_kernel();
void terminar_programa();

#endif /* UTILSMEMORIA_H_ */