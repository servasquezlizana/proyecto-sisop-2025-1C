#ifndef UTILSIO_H_
#define UTILSIO_H_

#include <utils/utils.h>

t_log* logger_io;
t_log* logger_obligatorio_io;
t_config* config_io;

int fd_conexion_server_kernel;

char * ip_kernel;
char * puerto_kernel;
char * log_level;

void iniciar_parametros_globales();
void iniciar_conexion_kernel();
void canal_kernel();


void enviarHandshakeIO(int respuestaEsperada, int fd_conexion);

void enviarHandshake_IO(int respuestaEsperada, char * nombre, int fd_conexion);
void recibirHandshake_IO(int respuestaEsperada, int unSocket, int * sleep_time);

void hacerHandshake(char * nombre, int * sleep_time);

void enviarHandshakeIO(int respuestaEsperada, int fd_conexion);

void terminar_programa();

#endif /* UTILSMEMORIA_H_ */