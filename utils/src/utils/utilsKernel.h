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
    int tiempo_io;
} pcb;


typedef struct {
    int id_cpu;
    int socket_dispatch;
    int socket_interrupt;
    bool ocupada;
} cpu_conexion;


typedef struct {
    int socket_dispatch;
    int id_cpu;
} args_dispatch_cpu;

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
    MEMORY_DUMP,
    CONSULTAR_DISPONIBILIDAD_MEMORIA
} t_operaciones_kernel_memoria;

typedef enum {
    IO_SOLICITUD = 4
} t_operaciones_kernel_io;

typedef struct {
    char* nombre;
    int socket;
    bool ocupado;
    t_list* cola_espera; // lista de pcb*
    pthread_mutex_t mutex;
} t_dispositivo_io;

typedef struct {
    int socket_io;
    int pid;
    t_dispositivo_io* dispositivo;
} t_args_io;

//LIsta y mutex para multiples cpu
extern t_list* lista_cpus;
extern pthread_mutex_t mutex_lista_cpus;


// Lista y mutex para dispositivos io
extern t_list* dispositivos_io; // dispositivos io
extern pthread_mutex_t mutex_lista_dispositivos_io;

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
extern pthread_mutex_t mutex_pid;


// Semaforo para avisar al planificador de largo plazo
extern sem_t sem_procesos_en_new_o_suspended_ready;
extern sem_t sem_procesos_en_ready;

//Semaforo mediano plazo
extern sem_t sem_procesos_en_ready;
extern sem_t sem_procesos_en_blocked;

extern int cliente_cpu_dispatch;
extern int cliente_io_global;
extern int cliente_cpu_interrupt;

extern int contador_pid;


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
bool memoria_disponible(int pid, int tamanio);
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
void inicializar_lista_dispositivos_io();
void inicializar_lista_mutex_dispositivos_io();
void destruir_lista_y_mutex_dispositivos_io();
int socket_de_dispositivo(char* nombre);
char* recibir_mensaje_de_io(int socket_cliente, t_log * unLogger);
void* hilo_esperar_respuesta_io(void* args);
void test_syscall_io_manual();
t_dispositivo_io* buscar_dispositivo_io(char* nombre);
void replanificar_por_fin_de_io(int pid_recibido);
bool enviar_a_io(t_dispositivo_io* disp, pcb* proceso);


bool existe_io(char* nombre);
void bloquear_por_io(pcb* p, t_dispositivo_io* disp, int tiempo);
void crear_nuevo_proceso(char* archivo, int tamanio);
char* leer_pseudocodigo(const char* path);
bool enviar_proceso_a_memoria(int pid, int tamanio, char* path_archivo);
void suspender_proceso_en_memoria(int pid);
void desuspender_proceso_en_memoria(int pid, int tamanio);
bool solicitar_memory_dump(int pid, int tamanio);
void notificar_finalizacion_a_memoria(int pid);
void inicializar_lista_cpus();
void inicializar_lista_mutex_cpus();
void inicializar_lista_asignacion_cpus();


pcb* buscar_y_remover_de_lista_por_pid(t_list* lista, int pid);

void inspeccionar_pcb_serializado(void* , int);

int obtener_socket_dispatch_para_enviar();
void registrar_cpu_dispatch(int socket_dispatch);
void enviar_interrupcion_a_cpu(int id_cpu, int pid);

typedef struct {
    int pid;
    int id_cpu;
} asignacion_cpu_proceso;

extern t_list* asignaciones_cpu;
extern pthread_mutex_t mutex_asignaciones;

void enviar_interrupcion_a_pid(int pid);




#endif /* UTILS_KERNEL_H_ */