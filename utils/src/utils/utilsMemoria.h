#ifndef UTILSMEMORIA_H_
#define UTILSMEMORIA_H_

#include<stdio.h>
#include<stdlib.h>
#include<signal.h>
#include<unistd.h>
#include<sys/socket.h>
#include<netdb.h>
#include<string.h>
#include<utils/utils.h>
#include<commons/log.h>
#include<commons/config.h>
#include<commons/string.h>
#include <pthread.h>

typedef struct 
{
    int PUERTO_ESCUCHA;
    int TAM_MEMORIA;
    int TAM_PAGINA;
    int ENTRADAS_POR_TABLA;
    int CANTIDAD_NIVELES;
    int RETARDO_MEMORIA;
    char* PATH_SWAPFILE;
    int RETARDO_SWAP;
    char* LOG_LEVEL;
    char* DUMP_PATH;
}config_memoria;


config_memoria inicializarConfiguracionMemoria(void);
int iniciarServidorMemoria(int);
void handshake_recibidos(int, int);
void* gestionar_hilo_cpu (void*);
void* gestionar_hilo_kernel (void*);

#endif /* UTILSMEMORIA_H_ */