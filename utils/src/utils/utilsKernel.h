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

void iniciar_parametros_globales();
void servidor_dispatch();
void servidor_interrupt();
void servidor_io();
void conectar_memoria();
void enviar_handshake(int, int);
void terminar_programa();
void handshake_recibidos(int, int);
void enviar_handshake(int, int);

#endif /* UTILS_KERNEL_H_ */
