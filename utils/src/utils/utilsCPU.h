#ifndef UTILSCPU_H_
#define UTILSCPU_H_

#include <utils/utils.h>

/* Variables de comunicaciones*/
int fd_conexion_server_dispatch;
int fd_conexion_server_interrupt;
int fd_conexion_server_memoria;

/* Variables config*/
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

char * identificador;

ciclo = 0;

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
}op_code_C_M;
typedef enum{
    INTERRUPCION,
    SYSCALL,
}op_code_C_K;

/* ESTRUCTURAS */
typedef struct
{
    int pid;
    int pc;
} PID_PC;

PID_PC* pid_pc;

/* PARAMETROS */
void iniciar_parametros_globales();

/* COMUNICACIONES */
void iniciar_conexion_modulos();
void canal_dispatch();
void canal_interrupt();
void canal_memoria();

/* CICLO DE EJECUCION */
void cicloDeEjecucion();
void decodeExecute(char* cmdLine);

/*SENDS*/
void enviarHandshake_CPU(int respuestaEsperada, int fd_conexion);
void enviarPaqueteMemoria(int fd_conexion, int instruccion, void* valoresAEnviar, void* masValores, void* yMasValores);

/*RCVS*/
void* recibirPaqueteKernel(int unSocket);
void* recibirPaqueteMemoria(int unSocket);

/* CHECK INTERRUPT */
void chequeoInterrupcion(int pid);

/* TERMINAR PROGRAMA */
void terminar_programa();

#endif /* UTILSCPU_H_ */