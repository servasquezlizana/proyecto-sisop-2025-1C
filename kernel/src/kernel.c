#include <stdio.h>
#include <utils/utilsKernel.h>

// Variables Globales

// Logger y configuración
t_log* logger_kernel;
t_config* config;
t_config* config_global_ptr; // Para poder liberar la configuración al final

// Colas de planificación

t_list* cola_new;                // Procesos recién creados
t_list* cola_ready;              // Listos para ejecutar
t_list* cola_exec;               // Ejecutando
t_list* cola_blocked;            // Bloqueados esperando I/O
t_list* cola_suspended_ready;    // Listos pero suspendidos
t_list* cola_suspended_blocked;  // Bloqueados y suspendidos
t_list* cola_exit;               // Finalizados

// Semáforos y Mutex

sem_t sem_procesos_en_new_o_suspended_ready; // Señaliza procesos en NEW o SUSPENDED_READY
sem_t sem_procesos_en_ready;                 // Señaliza procesos en READY
sem_t sem_procesos_en_blocked;               // Señaliza procesos en BLOCKED

pthread_mutex_t mutex_cola_new = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_suspended_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_exec = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_blocked = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_suspended_blocked = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_exit = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_pid = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_asignaciones = PTHREAD_MUTEX_INITIALIZER;
t_list* asignaciones_cpu;


//LIsta y mutex de cpus multiples
t_list* lista_cpus;
pthread_mutex_t mutex_lista_cpus = PTHREAD_MUTEX_INITIALIZER;


// Lista y mutex de dispositivos io
pthread_mutex_t mutex_lista_dispositivos_io = PTHREAD_MUTEX_INITIALIZER;
t_list* dispositivos_io;


// Conexiones a módulos externos

//int cliente_cpu_dispatch = -1;   // Socket para CPU Dispatch
//int cliente_cpu_interrupt = -1;  // Socket para CPU Interrupt
//int cliente_io_global = -1;      // Socket para IO

// Función principal del Kernel

int main(int argc, char *argv[]) {
    argv[1] = "MEMORIA_IO";
    argv[2] = "90";
    
    /*if (argc < 3) {
        printf("Cantidad de Argumentos Ingresados Invalida\n");
        exit(EXIT_FAILURE);
    }*/
    
    char *archivo_pseudocodigo = argv[1];
    int tamanio_proceso = atoi(argv[2]);

    // 1. Cargar configuración global del Kernel
    cargar_config_kernel(); // Inicializa config_kernel_global

    // 2. Inicializar logger
    t_log_level log_level = log_level_from_string(config_kernel_global.LOG_LEVEL);
    logger_kernel = log_create("kernel.log", "KERNEL", 1, log_level);
    sockets_interrupt_pendientes = list_create();

    // 5. Inicializar servidores para CPU (Dispatch, Interrupt) e IO
    int server_dispatch = iniciar_servidor(NULL, config_kernel_global.PUERTO_KERNEL_DISPATCH, logger_kernel, "DISPATCH");
    int server_interrupt = iniciar_servidor(NULL, config_kernel_global.PUERTO_KERNEL_INTERRUPT, logger_kernel, "INTERRUPT");
    int server_io = iniciar_servidor(NULL, config_kernel_global.PUERTO_IO, logger_kernel, "IO");

    log_info(logger_kernel, "Kernel escuchando en DISPATCH (puerto %s), INTERRUPT (puerto %s) y IO (puerto %s)",
        config_kernel_global.PUERTO_KERNEL_DISPATCH,
        config_kernel_global.PUERTO_KERNEL_INTERRUPT,
        config_kernel_global.PUERTO_IO);
    
    // 6. Crear hilos para atender conexiones de CPU y IO
    pthread_t hilo_dispatch, hilo_interrupt, hilo_io;
    pthread_create(&hilo_dispatch, NULL, atender_dispatch, (void*)&server_dispatch);
    pthread_create(&hilo_interrupt, NULL, atender_interrupt, (void*)&server_interrupt);
    pthread_create(&hilo_io, NULL, atender_io, (void*)&server_io);

    // 7. Inicializar colas y mutex de planificación
    inicializar_colas_planificacion();
    inicializar_colas_mutex_planificacion();
    
    // 7.1 Inicializar listas adicionales
    inicializar_lista_cpus();
    inicializar_lista_mutex_cpus();
    inicializar_lista_asignacion_cpus();
    inicializar_lista_dispositivos_io();
    inicializar_lista_mutex_dispositivos_io();

    // 8. Inicializar semáforos
    sem_init(&sem_procesos_en_new_o_suspended_ready, 0, 0);
    sem_init(&sem_procesos_en_ready, 0, 0);
    sem_init(&sem_procesos_en_blocked, 0, 0);

    // Inicializar lista y mutex de dispositivos io
    inicializar_lista_dispositivos_io();
    inicializar_lista_mutex_dispositivos_io();

    // Inicializar lista y mutex de cpus
    inicializar_lista_cpus();
    inicializar_lista_mutex_cpus();
    inicializar_lista_asignacion_cpus();


    printf("Presione ENTER para comenzar la planificación\n");
    getchar();
    //sleep(3);
    //test_syscall_io_manual();
    
    // 9. Crear hilos de planificadores (largo, corto y mediano plazo)
    pthread_t hilo_largo_plazo, hilo_corto_plazo, hilo_mediano_plazo;
    pthread_create(&hilo_largo_plazo, NULL, planificador_largo_plazo, (void*)&config_kernel_global);
    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_create(&hilo_mediano_plazo, NULL, planificador_mediano_plazo, NULL);

    // Crear el proceso inicial usando los argumentos
    log_info(logger_kernel, "Creando primer proceso..");
    crear_nuevo_proceso(archivo_pseudocodigo, tamanio_proceso);

    // 10. Esperar finalización de todos los hilos (el kernel queda corriendo)
    pthread_join(hilo_dispatch, NULL);
    pthread_join(hilo_interrupt, NULL);
    pthread_join(hilo_io, NULL);
    pthread_join(hilo_largo_plazo, NULL);
    pthread_join(hilo_corto_plazo, NULL);
    pthread_join(hilo_mediano_plazo, NULL);

    // 11. Liberar recursos y finalizar
    limpiar_memoria_kernel();  // Nueva función que libera toda la memoria

    close(server_dispatch);
    close(server_interrupt);
    close(server_io);
    return 0;
}
/*
void test_syscall_io_manual() { //Hardcodea la SYSCALL IO IMPRESORA 5000, IO IMPRESORA 500 e IO IMPRESORA 500
     // Crear PCB simulados
    pcb* p1 = crear_pcb(100);
    pcb* p2 = crear_pcb(101);
    pcb* p3 = crear_pcb(102);

    t_dispositivo_io* disp_impresora = buscar_dispositivo_io("IMPRESORA");

    if (!disp_impresora) {
        log_error(logger_kernel, "Dispositivo IO 'IMPRESORA' no encontrado");
        return;
    }

    log_info(logger_kernel, "Probando desconexión de IO con procesos en cola");

    bloquear_por_io(p1, disp_impresora, 10000);  // 10 segundos
    bloquear_por_io(p2, disp_impresora, 500);   // queda en cola
    bloquear_por_io(p3, disp_impresora, 500);   // queda en cola
    
}
*/