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
    char* PATH_INSTRUCCIONES;
}config_memoria;

typedef struct {
    int nro_pagina;
    int presente;
    int marco;
    int uso; // Si esta en swap o no
    int modificado; // Para saber si es necesario modificar el SWAP 
} t_entrada_pagina;

typedef struct t_nivel_tabla {
    int id_tabla;
    int nivel; // 0 = raíz, va subiendo
    t_list* entradas; // Si nivel == NIVEL_FINAL-1 => lista de t_entrada_pagina*
                     // Si nivel < NIVEL_FINAL-1 => lista de t_nivel_tabla*
} t_nivel_tabla;

// Estructura de proceso
typedef struct {
    int pid;
    t_list* instrucciones;
    t_nivel_tabla* tabla_paginas;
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

typedef enum{
    ACTUALIZAR_PC,
    P_INSTRUCCION,
    R_MEM,
    W_MEM,
    PAG_COMPLETA,
    MARCO,
    ACTUALIZAR_MEM
}t_operaciones_cpu;

typedef struct {
    t_operaciones_cpu codigo_operacion;
    t_buffer* buffer;
} t_paquete_CPU;

extern t_dictionary* procesos_en_memoria;  
extern pthread_mutex_t tabla_mxt;
extern pthread_mutex_t id_tabla_mxt;
extern t_dictionary* pseudocodigo;
extern t_log* logger_memoria;
extern pthread_mutex_t pseudocodigo_mtx;
extern config_memoria config_data_memoria;
extern int contador_id_tabla;
extern t_dictionary *marcos_por_pid;     // Diccionario PID → lista de marcos asignados
extern bool* marcos_libres; // Bitmap de marcos
extern int total_marcos;



config_memoria inicializarConfiguracionMemoria(void);
int iniciarServidorMemoria(int);
void handshake_recibidos(int, int);
void* gestionar_hilo_cpu (void*);
void* gestionar_hilo_kernel (void*);
void almacenar_pseudocodigo(int, char*, t_dictionary*);
t_paquete_kernel* recibir_paquete_kernel(int);
t_paquete_CPU* recibir_paquete_cpu(int);
void crear_proceso(int, char*, int, t_dictionary*, t_log*);
char* deserializar_crear_proceso(t_buffer*, int*);
void procesar_creacion_proceso(t_paquete_kernel*, int, t_dictionary*, t_log*);
void inicializar_proceso(int, int);
void suspender_proceso(int); // Ya incluida
void finalizar_proceso(int);
void reanudar_proceso(int, int);
char* obtener_instruccion(int, int); 
void retardo(int);
void enviar_paquete_instruccion(int, char*, t_log*, int);
char* buscar_instruccion_por_pc(char*, int);
void enviar_instruccion(int, t_paquete_CPU*, t_log*);
void deserializar_buffer(int, t_paquete_CPU*, int*, int*, int*);
t_nivel_tabla* crear_tabla_nivel(int);
int generar_id_tabla();
void liberar_tabla_nivel(t_nivel_tabla*);
void inicializar_estructuras_memoria();
#endif /* UTILSMEMORIA_H_ */