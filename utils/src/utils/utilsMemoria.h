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
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <libgen.h>
#include <stdbool.h>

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
    int numero_pagina;
    int marco;
    int usado; // Si esta en swap o no
    int modificado; // Para saber si es necesario modificar el SWAP 
} t_entrada_pagina;

// Estructura de tabla multinivel
typedef struct{
    bool es_hoja;
    union {
        t_list* tablas_hijas;
        t_list* entradas_pagina;
    } contenido;
} t_nivel_tabla;

// Estructura de proceso
typedef struct {
    int pid;
    t_list* instrucciones;
    t_nivel_tabla* tabla_paginas;
} Proceso;

typedef enum{
    CREACION_PROCESO,
    SUSPENCION_PROCESO,
    DES_SUSPENCION_PROCESO,
    FINALIZACION_PROCESO,
    MEMORY_DUMP,
    CONSULTAR_DISPONIBILIDAD_MEMORIA
}t_operaciones_kernel;

typedef struct {
    t_operaciones_kernel codigo_operacion;
    t_buffer* buffer;
} t_paquete_kernel;

typedef enum{
    P_INSTRUCCION,
    W_MEM,
    R_MEM,
    TAM_PAGS,
    OK,
    ACTUALIZAR_MEM,
    PAG_COMPLETA,
    MARCO,
    PAGINA
}t_operaciones_cpu;

typedef struct {
    t_operaciones_cpu codigo_operacion;
    t_buffer* buffer;
} t_paquete_CPU;

typedef struct {
    int accesos_tablas_paginas;
    int instrucciones_solicitadas;
    int bajadas_a_swap;
    int subidas_a_memoria;
    int lecturas_memoria;
    int escrituras_memoria;
} t_metricas_proceso;

typedef struct {
    FILE* archivo;              
    pthread_mutex_t mutex;      
    int tam_pagina;
    int cant_frames;          
    bool* bitmap_frames;       // Bitmap de páginas libres/ocupadas
} t_swap_manager;

typedef struct {
    int pid;
    int nro_pagina;
    int frame_swap;
} t_pagina_swap;

extern t_list* paginas_en_swap;
extern t_list* lista_tablas_de_paginas;
extern t_dictionary* tablas_por_proceso;  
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
extern void* memoria_principal;
extern t_dictionary* metricas_por_pid; // clave = string del PID, valor = t_metricas_proceso*
extern pthread_mutex_t metricas_mtx;
extern t_swap_manager* swap;
extern t_dictionary* tablas_por_pid;


config_memoria inicializarConfiguracionMemoria(void);
int iniciarServidorMemoria(int);
bool handshake_recibidos(int, int, int);
void* gestionar_hilo_cpu (void*);
void* gestionar_hilo_kernel(void*);
void almacenar_pseudocodigo(int, char*);
t_paquete_kernel* recibir_paquete_kernel(int);
t_paquete_CPU* recibir_paquete_cpu(int);
void inicializar_metricas(int);
void inicializar_estructuras_memoria();
void procesar_creacion_proceso(t_paquete_kernel*, int);
char* deserializar_crear_proceso(t_buffer*, int*, int*);
int generar_id_tabla();
t_nivel_tabla* crear_tabla_nivel(int, int*, int);
void inicializar_proceso(int, int, int);
void suspender_proceso(int, t_nivel_tabla*); // Ya incluida
void reanudar_proceso(int, t_nivel_tabla*);
void procesar_finalizacion_proceso(t_paquete_kernel*, int);
void liberar_tabla_nivel(t_nivel_tabla*);
void finalizar_proceso(int);
char* obtener_instruccion(int, int); 
void retardo(int);
void enviar_paquete_instruccion(int, char*, t_operaciones_cpu, t_log*, int);
void enviar_configuracion_a_cpu(int);
void enviar_instruccion(int, t_paquete_CPU*, t_log*);
void deserializar_buffer(int, t_paquete_CPU*, int*, int*, int*);
void recibir_lectura_memoria(int, t_paquete_CPU*);
void marcar_modificado_en_tabla(t_nivel_tabla*, int);
void recibir_escritura_memoria(int, t_paquete_CPU*);
void recibir_pagina_completa(int, t_paquete_CPU*);
void recibir_marco(int, t_paquete_CPU*);
void recibir_pagina(int, t_paquete_CPU*);
void recibir_actualizar_memoria(int, t_paquete_CPU*);
void dump_memoria(t_paquete_kernel*, int);
void dump_proceso(int);
void procesar_desuspension_proceso(t_paquete_kernel*, int);
void procesar_suspension_proceso(t_paquete_kernel*, int);
void* gestion_MultiProcesamiento();
void disponibilidad_memoria(int,int, int);
void procesar_disponibilidad_memoria(t_paquete_kernel*, int);
void finalizar_memoria(void);
t_swap_manager* inicializar_swap(void);
t_entrada_pagina* buscar_entrada_pagina(int, char**);
t_nivel_tabla* buscar_tabla_hoja(int);
void finalizar_swap(void);
void guardar_pagina_en_swap(int,int,void*);
void* cargar_pagina_desde_swap(int, int);
void liberar_paginas_swap(int);
void inicializar_marcos(int);
void asignar_marcos_a_tabla(t_nivel_tabla*, int, int*, int);
int obtener_marco_por_pid(int);
int obtener_marco_libre_global(void);
#endif /* UTILSMEMORIA_H_ */
