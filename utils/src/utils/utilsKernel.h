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
#include <pthread.h>
#include <utils/utils.h> 
#include <time.h>
#include <stdint.h>
#include <commons/collections/list.h>
#include <semaphore.h>

// Declaraciones de variables globales
extern t_log* logger_kernel;
typedef struct {
    char* IP_MEMORIA;
    char* PUERTO_MEMORIA;
    char* IP_KERNEL;
    char* PUERTO_KERNEL_DISPATCH;
    char* PUERTO_KERNEL_INTERRUPT;
    char* PUERTO_IO;
    char* LOG_LEVEL;
    char* ALGORITMO_INGRESO_A_READY;
    char* ALGORITMO_CORTO_PLAZO;
    double ESTIMACION_INICIAL;
    double ALPHA;
} config_kernel;

extern config_kernel config_kernel_global;

// Estados de los procesos
typedef enum {
    NEW, READY, EXEC, BLOCKED, SUSPENDED_READY, SUSPENDED_BLOCKED, EXIT, ESTADO_CANTIDAD
} estado_proceso;

// PCB: tiene la info necesaria para gestionar cada proceso
typedef struct {
    unsigned int pid;
    unsigned int pc;
    unsigned int me[ESTADO_CANTIDAD];
    long long unsigned int mt[ESTADO_CANTIDAD];
    time_t tiempo_inicio_estado;
    estado_proceso estado_actual;
    int memoria_requerida;
    double estimacion_anterior;
    double ultima_rafaga_real;
} pcb;

typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCKED,
    SUSPENDED_BLOCKED,
    SUSPENDED_READY,
    EXIT,
    VACIO
} estado_t;

typedef struct {
    int TID;
    int prioridad;
    PCB* PCBAsociado;
    t_list* mutexActuales;
    void* colaActual;
    estado_t tipoCola;
    bool eliminarse;
    int program_counter;
} TCB;


typedef enum {
    PROCESSO,
    INTERRUPCION,
    SYSCALL,
    NEW_CPU
} t_operaciones_cpu_kernel;

typedef enum {
    CREACION_PROCESO,
    SUSPENCION_PROCESO,
    DES_SUSPENCION_PROCESO,
    FINALIZACION_PROCESO,
    MEMORY_DUMP
} t_operaciones_kernel_memoria;

typedef enum {
    IO_SOLICITUD = 4
} t_operaciones_kernel_io;

//usamos listas para los planificadores

extern t_list* cola_new;                // procesos recién creados
extern t_list* cola_ready;             // listos para ejecutar
extern t_list* cola_exec;              // ejecutando (puede ser solo un puntero si tenés 1 CPU)
extern t_list* cola_blocked;           // bloqueados esperando I/O
extern t_list* cola_suspended_ready;   // listos pero suspendidos
extern t_list* cola_exit;              // finalizados
extern t_list* cola_suspended_blocked; // bloqueados y suspendidos

// Mutex para proteger cada cola
extern pthread_mutex_t mutex_cola_new;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_exec;
extern pthread_mutex_t mutex_cola_blocked;
extern pthread_mutex_t mutex_cola_suspended_ready;
extern pthread_mutex_t mutex_cola_suspended_blocked;
extern pthread_mutex_t mutex_cola_exit;

// Semaforo para avisar al planificador de largo plazo
extern sem_t sem_procesos_en_new_o_suspended_ready;

extern sem_t sem_procesos_en_ready;

//Semaforo mediano plazo
extern sem_t sem_procesos_en_ready;
extern sem_t sem_procesos_en_blocked;

extern int cliente_cpu_dispatch;
extern int cliente_io_global;
extern int cliente_cpu_interrupt;
extern int conexion_memoria;


void iniciar_parametros_globales();
void servidor_dispatch();
void servidor_interrupt();
void servidor_io();
void conectar_memoria();
void enviar_handshake(int, int);
void terminar_programa();
void handshake_recibidos(int, int);
void enviar_handshake(int, int);
config_kernel cargar_config_kernel();
void* atender_dispatch(void* ptr_socket);
void* atender_interrupt(void* ptr_socket);
void* atender_io(void* ptr_socket);
pcb* crear_pcb(unsigned int pid);
void cambiar_estado(pcb* pcb, estado_proceso nuevo_estado);
void imprimir_metricas(pcb* pcb);
void inicializar_colas_planificacion();
void inicializar_colas_mutex_planificacion();
void destruir_colas_planificacion();
void destruir_colas_mutex_planificacion();
void destruir_semaforos();
void mover_proceso(t_list* origen, t_list* destino, pcb* proceso, estado_proceso nuevo_estado);
bool memoria_disponible(int memoria_requerida);
void* planificador_largo_plazo(void* arg);
void* planificador_corto_plazo(void* arg);
void enviar_a_cpu(pcb* proceso);
pcb* buscar_y_remover_de_exec(int pid);
double estimar_rafaga(pcb* proceso);
void* planificador_mediano_plazo(void* arg);
void* atender_dispatch(void* ptr_socket);
void* atender_interrupt(void* ptr_socket);
void* atender_io(void* ptr_socket);
void verificar_desalojo_srt(pcb* recien_llegado);
char* obtener_instruccion(pcb* p, int linea);


bool existe_io(char* nombre);
void bloquear_por_io(pcb* p, char* dispositivo, int tiempo);
bool dump_memoria(int pid);
void crear_nuevo_proceso(char* archivo, int tamanio);
char* leer_pseudocodigo(const char* path);
bool enviar_proceso_a_memoria(int pid, int tamanio, const char* path_archivo);


pcb* buscar_y_remover_de_lista_por_pid(t_list* lista, int pid);

TCB* crearTCB(int prioridadHilo, PCB* procesoAsociado);
void eliminarTCB(TCB* tcb);

void inicializarColas();
void encolarTCBReady(TCB* hilo);
TCB* desencolarTCBReady();


#endif /* UTILS_KERNEL_H_ */