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
t_list* CACHE;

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
} op_code_C_M;
typedef enum{
    PROCESSO,
    INTERRUPCION,
    SYSCALL,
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
    int pagina;
    char* contenido;
    int R;
    int M;
    char* direccion_fisica_asociada;
} cache;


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
void ejecutar_write(char* direccion_logica, char* datos);
void ejecutar_read(char* direccion, char* tamanio);

/* Memory Management Unit */
char* MemManagementUnit(int direccion_logica);

/* Cache */
int mem_cache_w(char* direccion_fisica, char* datos);
int admin_cache(char* direccion_fisica);

/*SENDS*/
void enviarPaqueteMemoria(int fd_conexion, int instruccion, void* valoresAEnviar, void* masValores, void* yMasValores);
void enviarPaqueteKernel(int fd_conexion, int instruccion, void* valoresAEnviar);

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
cache* _find_direccion_fisica(t_list* CACHE, char* direccion_fisica);
void _destroy_by_reemplazo(t_list* CACHE, int caso);
void entrada_destroy(void* ptr);
void agrego_entrada_cache(cache* entrada, char* direccion_fisica, char* datos);


#endif /* UTILSCPU_H_ */