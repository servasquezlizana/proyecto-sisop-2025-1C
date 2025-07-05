#ifndef UTILSCPU_H_
#define UTILSCPU_H_

#include <utils/utils.h>
#include <math.h>

/* Variables de comunicaciones*/
int fd_conexion_server_dispatch;
int fd_conexion_server_interrupt;
int fd_conexion_server_memoria;

/* Variables config*/
t_config* config_cpu;

char* ip_memoria;
char* puerto_memoria;
char* ip_kernel;
char* puerto_escucha_dispatch;
char* puerto_escucha_interrupt;
int entradas_tlb;
char* reemplazo_tlb;
int entradas_cache;
char* reemplazo_cache;
int retardo_cache;
char* log_level;

/* Looger */
t_log* logger_cpu;
t_log* logger_obligatorio_cpu;

/* Globales */
char* identificador;
int ciclo = 0;
int tam_pags = 0;
int cant_entradas_tabla = 0;
int cant_niveles = 0;
int cache_habilitada = 0;
int tlb_habilitada = 0;

/* Listas */
t_list* TransLookasideBuffer;

// Array y variables de control
cache_entry* cache_memoria;
int puntero_clock = 0;
int cache_entradas_ocupadas = 0;

/* CODIFICACION */
typedef enum
{
	NOOP,
	WRITE,
	READ,
    GOTO,
    IO,
    INIT_PROC,
    DUMP_MEMORY,
	EXIT,
} instruction_code; 
typedef enum{
    P_INSTRUCCION,
    W_MEM,
    R_MEM,
    ACTUALIZAR_PC,
    TAM_PAGS,
    OK,
    ACTUALIZAR_MEM,
    PAG_COMPLETA,
    MARCO,
} op_code_C_M;
typedef enum{
    PROCESSO,
    INTERRUPCION,
    SYSCALL,
    NEW_CPU,
} op_code_C_K;

/* ESTRUCTURAS */
typedef struct
{
    int pid;
    int pc;
} PID_PC;

PID_PC* pid_pc;

typedef struct
{
   int pagina;      // Número de página del proceso
   int marco;       // Número de marco físico en memoria (esencial para write-back)
   char* contenido; // Contenido de la página (tamaño: tam_pags)
   int R;           // Bit de Referencia/Uso (para CLOCK y CLOCK-M)
   int M;           // Bit de Modificado (para CLOCK-M y write-back)
} cache_entry;

typedef struct
{
    int pag;
    char* marco;
} tlb;

/* PARAMETROS */
void iniciar_parametros_globales();

/* COMUNICACIONES */
void iniciar_conexion_modulos();
void canal_dispatch();
void canal_interrupt();
void canal_memoria();

/* CREACION DE TLB Y CACHE */
void crear_estructuras_tlb_cache();

/* CICLO DE EJECUCION */
void cicloDeEjecucion();
void decodeExecute(char* cmdLine);
void ejecutar_operacion_write_read(char* direccion_logica, char* datos, char* tamanio, int caso)

/* Translation Lookside Buffer */
void tlb_w(int pagina, char* marco);

// Esta función ahora se encarga de todo: buscar, reemplazar y escribir en caché
void gestionar_escritura_en_cache(int pagina, char* datos_parciales, int desplazamiento);

// Esta función se encarga de leer de la caché o traer de memoria si hay miss
char* gestionar_lectura_de_cache(int pagina, int desplazamiento, int tamanio_a_leer);

// Función para actualizar la memoria al desalojar un proceso
void flush_cache_a_memoria();


/*SENDS*/
void enviarPaqueteMemoria(int fd_conexion, int instruccion, void* valoresAEnviar, void* masValores, void* yMasValores);
void enviarPaqueteKernel(int fd_conexion, int instruccion, void* valoresAEnviar);
void enviarHandshake_CPU(int respuestaEsperada, int fd_conexion);
void actualizar_memoria();


/*RCVS*/
void* recibirPaqueteKernel(int unSocket);
void* recibirPaqueteMemoria(int unSocket);
void recibirOKMemoria(int unSocket);

/* CHECK INTERRUPT */
void chequeoInterrupcion(int pid);

/* TERMINAR PROGRAMA */
void terminar_programa();

/* EXTRAS */
char* quitar_barras_y_concatenar(char* stringg);
instruction_code getInstructionCode(char* instr);
tlb* _find_marco_by_page(t_list* TransLookasideBuffer, int page);
void agrego_entrada_tlb(tlb* entrada, int pagina, char* marco);
int _index_entrada_tlb(tlb* entrada);

int concatenar(int x, int y);
static int find_pagina_in_cache(int pagina);

#endif /* UTILSCPU_H_ */