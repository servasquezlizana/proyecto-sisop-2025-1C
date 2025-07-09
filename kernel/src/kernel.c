/*#include <stdio.h>
#include <utils/utilsKernel.h>

// Globales

t_log* logger_kernel;
t_config* config;

// Colas de planificación
t_list* cola_new;
t_list* cola_ready;
t_list* cola_exec;
t_list* cola_blocked;
t_list* cola_suspended_ready;
t_list* cola_suspended_blocked;
t_list* cola_exit;

// Semáforos y mutex
sem_t sem_procesos_en_new_o_suspended_ready;
sem_t sem_procesos_en_ready;
sem_t sem_procesos_en_blocked;
pthread_mutex_t mutex_cola_new = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_suspended_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_exec = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_blocked = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_suspended_blocked = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_exit = PTHREAD_MUTEX_INITIALIZER;

int cliente_cpu_dispatch = -1;
int cliente_cpu_interrupt = -1;
int cliente_io_global = -1;
int conexion_memoria = -1;


int main() {
    cargar_config_kernel(); // Inicializa config_kernel_global

    t_log_level log_level = log_level_from_string(config_kernel_global.LOG_LEVEL);
    logger_kernel = log_create("kernel.log", "KERNEL", 1, log_level);

    // Conexión cliente a Memoria
    conexion_memoria = crear_conexion(config_kernel_global.IP_MEMORIA, config_kernel_global.PUERTO_MEMORIA, logger_kernel, NULL);
    if (conexion_memoria == -1) {
        log_error(logger_kernel, "Error al conectar con Memoria");
        return 1;
    }

    // Handshake: soy Kernel (1)
    enviarHandshake(CREACION_PROCESO, 1, conexion_memoria);
    log_info(logger_kernel, "Conectado exitosamente a Memoria por socket %d", conexion_memoria);

    // Servidores para CPU DISPATCH e INTERRUPT
    int server_dispatch = iniciar_servidor(NULL, config_kernel_global.PUERTO_KERNEL_DISPATCH, logger_kernel, "DISPATCH");
    int server_interrupt = iniciar_servidor(NULL, config_kernel_global.PUERTO_KERNEL_INTERRUPT, logger_kernel, "INTERRUPT");
    int server_io = iniciar_servidor(NULL, config_kernel_global.PUERTO_IO, logger_kernel, "IO");

    log_info(logger_kernel, "Kernel escuchando en DISPATCH (puerto %s), INTERRUPT (puerto %s) y IO (puerto %s)",
        config_kernel_global.PUERTO_KERNEL_DISPATCH,
        config_kernel_global.PUERTO_KERNEL_INTERRUPT,
        config_kernel_global.PUERTO_IO);

    pthread_t hilo_dispatch, hilo_interrupt, hilo_io;
    pthread_create(&hilo_dispatch, NULL, atender_dispatch, (void*)&server_dispatch);
    pthread_create(&hilo_interrupt, NULL, atender_interrupt, (void*)&server_interrupt);
    pthread_create(&hilo_io, NULL, atender_io, (void*)&server_io);

    inicializar_colas_planificacion();
    inicializar_colas_mutex_planificacion();

    sem_init(&sem_procesos_en_new_o_suspended_ready, 0, 0);
    sem_init(&sem_procesos_en_ready, 0, 0);
    sem_init(&sem_procesos_en_blocked, 0, 0);

    // Crear hilos de planificadores
    pthread_t hilo_largo_plazo, hilo_corto_plazo, hilo_mediano_plazo;
    pthread_create(&hilo_largo_plazo, NULL, planificador_largo_plazo, (void*)&config_kernel_global);
    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_create(&hilo_mediano_plazo, NULL, planificador_mediano_plazo, NULL);

    // El kernel queda corriendo, esperando conexiones y solicitudes reales
    pthread_join(hilo_dispatch, NULL);
    pthread_join(hilo_interrupt, NULL);
    pthread_join(hilo_io, NULL);
    pthread_join(hilo_largo_plazo, NULL);
    pthread_join(hilo_corto_plazo, NULL);
    pthread_join(hilo_mediano_plazo, NULL);

    destruir_colas_planificacion();
    destruir_colas_mutex_planificacion();
    destruir_semaforos();

    log_info(logger_kernel, "Finalizando Kernel");
    log_destroy(logger_kernel);
    close(conexion_memoria);
    close(server_dispatch);
    close(server_interrupt);
    close(server_io);
    return 0;
}*/