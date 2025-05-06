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
#include<commons/collections/dictionary.h>
#include<commons/collections/list.h>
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

// Estructura de proceso
typedef struct {
    int pid;
    t_list* instrucciones;
} Proceso;

typedef enum{
    CREACION_PROCESO,
    FINALIZACION_PROCESO,
    CREACION_HILO,
    FINALIZACION_HILO,
    MEMORY_DUMP,
}t_operaciones_kernel;

typedef struct {
    t_operaciones_kernel codigo_operacion;
    t_buffer* buffer;
} t_paquete_kernel;


config_memoria inicializarConfiguracionMemoria(void);
int iniciarServidorMemoria(int);
void handshake_recibidos(int, int);
void* gestionar_hilo_cpu (void*);
void* gestionar_hilo_kernel (void*);
void almacenar_pseudocodigo(int, char*, t_dictionary*);
t_paquete_kernel* recibir_paquete_kernel(int);
void crear_proceso(int, char*, int, t_dictionary*, t_log*);
char* deserializar_crear_proceso(t_buffer*, int*);
void procesar_creacion_proceso(t_paquete_kernel*, int, t_dictionary*, t_log*);
void eliminar_paquete_memoria (t_paquete_kernel*);
void prueba_logger_y_diccionario(void);
#endif /* UTILSMEMORIA_H_ */