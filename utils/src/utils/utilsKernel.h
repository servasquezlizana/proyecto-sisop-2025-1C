#ifndef UTILS_KERNEL_H_
#define UTILS_KERNEL_H_

//Header con definiciones, estructuras y funciones auxiliares para el módulo Kernel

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

// VARIABLES GLOBALES 

// Logger global para el kernel
extern t_log* logger_kernel;

// Estructura para almacenar la config del kernel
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
    double TIEMPO_SUSPENSION;
} config_kernel;

// Instancia global de la configuración
extern config_kernel config_kernel_global;

// ENUMS Y TIPOS

// Estados posibles de un proceso
typedef enum {
    NEW, READY, EXEC, BLOCKED, SUSPENDED_READY, SUSPENDED_BLOCKED, EXIT, ESTADO_CANTIDAD
} estado_proceso;

// PCB: tiene la info necesaria para gestionar cada proceso
typedef struct {
    unsigned int pid;                        // Identificador
    unsigned int pc;                         // Program Counter
    unsigned int me[ESTADO_CANTIDAD];        // Cantidad de veces que pasó por cada estado
    long long unsigned int mt[ESTADO_CANTIDAD]; // Tiempo total en cada estado
    time_t tiempo_inicio_estado;             // Marca de tiempo de entrada al estado actual
    estado_proceso estado_actual;            // Estado actual del proceso
    int memoria_requerida;                   // Memoria solicitada
    char* path_archivo;                      // Path del archivo de instrucciones
    double estimacion_anterior;              // Estimación anterior de ráfaga (para SRT)
    double ultima_rafaga_real;               // Última ráfaga real ejecutada
    time_t tiempo_inicio_burst;              // Marca de tiempo de inicio de la ráfaga en EXEC
    int tiempo_io;                           // Tiempo de IO 
} pcb;

// Estructura para representar una CPU conectada
typedef struct {
    int id_cpu;             // Identificador de la CPU
    int socket_dispatch;    // Socket para canal de dispatch
    int socket_interrupt;   // Socket para canal de interrupciones
    bool ocupada;           // Indica si la CPU está ocupada
} cpu_conexion;

// Argumentos para el hilo de dispatch de CPU
typedef struct {
    int socket_dispatch;
    int id_cpu;
} args_dispatch_cpu;

typedef struct {
    int id_cpu;
    int socket_interrupt;
} interrupt_pendiente;

extern t_list* sockets_interrupt_pendientes;

// Operaciones posibles entre CPU y Kernel
typedef enum {
    PROCESSO,
    INTERRUPCION,
    SYSCALL,
    NEW_CPU
} t_operaciones_cpu_kernel;

// Operaciones posibles entre Kernel y Memoria
typedef enum {
    CREACION_PROCESO,
    SUSPENCION_PROCESO,
    DES_SUSPENCION_PROCESO,
    FINALIZACION_PROCESO,
    MEMORY_DUMP,
    CONSULTAR_DISPONIBILIDAD_MEMORIA
} t_operaciones_kernel_memoria;

// Operaciones posibles entre Kernel e IO
typedef enum {
    IO_SOLICITUD = 4
} t_operaciones_kernel_io;

// Estructura para representar un dispositivo de IO
typedef struct {
    char* nombre;
    int socket;
    bool ocupado;
    t_list* cola_espera; // lista de pcb*
} t_dispositivo_io;

// Argumentos para el hilo de atención de IO
typedef struct {
    int socket_io;
    int pid;
    t_dispositivo_io* dispositivo;
} t_args_io;

// Estructura para manejar timers de procesos bloqueados
typedef struct {
    int pid;
    pthread_t timer_thread;
    bool activo;
} timer_suspension;

// Argumentos para el hilo de timer de suspensión
typedef struct {
    int pid;
    timer_suspension* timer_info;
} args_timer_suspension;

// LISTAS Y MUTEX GLOBALES

// Lista de CPUs conectadas y su mutex
extern t_list* lista_cpus;
extern pthread_mutex_t mutex_lista_cpus;

// Lista de dispositivos IO y su mutex
extern t_list* dispositivos_io;
extern pthread_mutex_t mutex_lista_dispositivos_io;

// Lista de timers de suspensión y su mutex
extern t_list* timers_suspension;
extern pthread_mutex_t mutex_timers_suspension;

// Colas de planificación y sus mutex
extern t_list* cola_new;                // Procesos recién creados
extern t_list* cola_ready;              // Listos para ejecutar
extern t_list* cola_exec;               // Ejecutando
extern t_list* cola_blocked;            // Bloqueados esperando I/O
extern t_list* cola_suspended_ready;    // Listos pero suspendidos
extern t_list* cola_exit;               // Finalizados
extern t_list* cola_suspended_blocked;  // Bloqueados y suspendidos

extern pthread_mutex_t mutex_cola_new;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_exec;
extern pthread_mutex_t mutex_cola_blocked;
extern pthread_mutex_t mutex_cola_suspended_ready;
extern pthread_mutex_t mutex_cola_suspended_blocked;
extern pthread_mutex_t mutex_cola_exit;
extern pthread_mutex_t mutex_pid;

// SEMÁFOROS

// Semáforo para avisar al planificador de largo plazo
extern sem_t sem_procesos_en_new_o_suspended_ready;
extern sem_t sem_procesos_en_ready;

// Semáforos para mediano plazo
extern sem_t sem_procesos_en_blocked;

// Semáforo para CPUs disponibles
extern sem_t sem_cpus_disponibles;

// SOCKETS Y CONTADORES 

// Sockets globales para comunicación
extern int cliente_cpu_dispatch;
extern int cliente_io_global;
extern int cliente_cpu_interrupt;

// Contador global de PID
extern int contador_pid;

// FUNCIONES PRINCIPALES 

// Inicialización de parámetros y estructuras globales
void iniciar_parametros_globales();

// Funciones para iniciar servidores de escucha
void servidor_dispatch();
void servidor_interrupt();
void servidor_io();

// Conexión con memoria
void conectar_memoria();

// Handshake entre módulos
void enviar_handshake(int, int);
void handshake_recibidos(int, int);

// Finalización ordenada del programa
void terminar_programa();

// Carga de configuración desde archivo
config_kernel cargar_config_kernel();

// Funciones de atención de hilos para sockets
void* atender_dispatch(void* ptr_socket);
void* manejar_cpu_dispatch(void* ptr_socket);
void* atender_interrupt(void* ptr_socket);
void* atender_io(void* ptr_socket);

// Creación y gestión de PCB
pcb* crear_pcb(unsigned int pid);
void liberar_pcb(void* pcb_ptr);
void cambiar_estado(pcb* pcb, estado_proceso nuevo_estado);
void imprimir_metricas(pcb* pcb);

// Inicialización y destrucción de colas y mutex de planificación
void inicializar_colas_planificacion();
void inicializar_colas_mutex_planificacion();
void destruir_colas_planificacion();
void destruir_colas_mutex_planificacion();
void destruir_semaforos();

// Movimiento de procesos entre colas
void mover_proceso(t_list* origen, t_list* destino, pcb* proceso, estado_proceso nuevo_estado);

// Consulta de disponibilidad de memoria
bool memoria_disponible(int pid, int tamanio);

// Planificadores
void* planificador_largo_plazo(void* arg);
void* planificador_corto_plazo(void* arg);
void* planificador_mediano_plazo(void* arg);
void iniciar_planificacion_largo_plazo();

// Funciones de timer de suspensión
void inicializar_lista_timers_suspension();
void destruir_lista_timers_suspension();
void iniciar_timer_suspension(int pid);
void cancelar_timer_suspension(int pid);
void* hilo_timer_suspension(void* args);
void liberar_timer_suspension(void* timer_ptr);

// Envío de procesos a CPU
void enviar_a_cpu(pcb* proceso);

// Búsqueda y remoción de procesos en EXEC
pcb* buscar_y_remover_de_exec(int pid);

// Estimación de ráfaga para SRT
double estimar_rafaga(pcb* proceso);

// Funciones para algoritmo SRT
double calcular_tiempo_restante(pcb* proceso);
void verificar_desalojo_srt(pcb* recien_llegado);

// Obtención de instrucciones del pseudocódigo
char* obtener_instruccion(pcb* p, int linea);

// Inicialización y destrucción de listas y mutex de dispositivos IO
void inicializar_lista_dispositivos_io();
void inicializar_lista_mutex_dispositivos_io();
void destruir_lista_y_mutex_dispositivos_io();
void liberar_dispositivo_io(void* disp_void);

// Utilidades para dispositivos IO
int socket_de_dispositivo(char* nombre);
char* recibir_mensaje_de_io(int socket_cliente, t_log * unLogger);
void* hilo_esperar_respuesta_io(void* args);
void replanificar_por_fin_de_io(int pid_recibido);
bool enviar_a_io(t_dispositivo_io* disp, pcb* proceso);
pcb* buscar_pcb_por_pid(t_list* lista, int pid);
void eliminar_dispositivo_io(t_dispositivo_io* disp);
t_dispositivo_io* buscar_otro_dispositivo_io_optimo(char* nombre, int socket_excluido);
void transferir_cola_espera(t_dispositivo_io* origen, t_dispositivo_io* destino);
void logear_cola_espera(t_dispositivo_io* disp, t_log* logger);
bool existe_io(char* nombre);
void bloquear_por_io(pcb* p, t_dispositivo_io* disp, int tiempo);
void activar_dispositivo_io(t_dispositivo_io* disp);
t_dispositivo_io* buscar_mejor_dispositivo_io(char* nombre);

// Creación y gestión de procesos
void crear_proceso_inicial(char* archivo, int tamanio);
void crear_nuevo_proceso(char* archivo, int tamanio);
bool enviar_proceso_a_memoria(int pid, int tamanio, char* path_archivo);
void suspender_proceso_en_memoria(int pid);
bool desuspender_proceso_en_memoria(int pid, int tamanio);
bool solicitar_memory_dump(int pid, int tamanio);
void notificar_finalizacion_a_memoria(int pid);

// Inicialización de listas y mutex de CPUs
void inicializar_lista_cpus();
void inicializar_lista_mutex_cpus();
void inicializar_lista_asignacion_cpus();

// Utilidades para búsqueda y remoción de procesos por PID
pcb* buscar_y_remover_de_lista_por_pid(t_list* lista, int pid);

// Inspección de PCB serializado (debug)
void inspeccionar_pcb_serializado(void* , int);

// Obtención y registro de sockets de dispatch
int obtener_socket_dispatch_para_enviar();
void registrar_cpu_dispatch(int socket_dispatch, int id_cpu);

// Envío de interrupciones a CPU
void enviar_interrupcion_a_cpu(int id_cpu, int pid);

// ASIGNACIÓN CPU-PROCESO 

// Estructura para mapear procesos a CPUs
typedef struct {
    int pid;
    int id_cpu;
} asignacion_cpu_proceso;

// Lista y mutex para asignaciones CPU-proceso
extern t_list* asignaciones_cpu;
extern pthread_mutex_t mutex_asignaciones;

// Envío de interrupción a un proceso por PID
void enviar_interrupcion_a_pid(int pid);

// Funciones auxiliares para liberación de CPU
void liberar_cpu_de_proceso(int pid);
void liberar_cpu_y_asignacion_de_proceso(int pid);

// FUNCIÓN DE LIMPIEZA
// Libera toda la memoria al finalizar el programa (para evitar memory leaks)
void limpiar_memoria_kernel();

// Función de debug
void debug_mostrar_estado_colas();

#endif /* UTILS_KERNEL_H_ */