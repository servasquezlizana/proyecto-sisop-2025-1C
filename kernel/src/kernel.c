#include <stdio.h>
#include <utils/utilsKernel.h>

t_log* logger_kernel;
t_config* config;

t_list* cola_new;
t_list* cola_ready;
t_list* cola_exec;
t_list* cola_blocked;
t_list* cola_suspended_ready;
t_list* cola_suspended_blocked;
t_list* cola_exit;

int main() {
    config_kernel config = cargar_config_kernel();

    t_log_level log_level = log_level_from_string(config.LOG_LEVEL);
    logger_kernel = log_create("kernel.log", "KERNEL", 1, log_level);

    // Conexión cliente a Memoria
    int conexion_memoria = crear_conexion(config.IP_MEMORIA, config.PUERTO_MEMORIA, logger_kernel, NULL);
    if (conexion_memoria == -1) {
        log_error(logger_kernel, "Error al conectar con Memoria");
        return 1;
    }

    // Handshake: soy Kernel (1)
    enviarHandshake(3, 1, conexion_memoria);
    //enviar_handshake(conexion_memoria, 1);
    log_info(logger_kernel, "Conectado exitosamente a Memoria por socket %d", conexion_memoria);

    // Servidores para CPU DISPATCH e INTERRUPT
    int server_dispatch = iniciar_servidor(NULL, config.PUERTO_KERNEL_DISPATCH, logger_kernel, "DISPATCH");
    int server_interrupt = iniciar_servidor(NULL,config.PUERTO_KERNEL_INTERRUPT, logger_kernel, "INTERRUPT");
    int server_io = iniciar_servidor(NULL,config.PUERTO_IO , logger_kernel, "IO");


    log_info(logger_kernel, "Kernel escuchando en DISPATCH (puerto %s) y INTERRUPT (puerto %s)", config.PUERTO_KERNEL_DISPATCH, config.PUERTO_KERNEL_INTERRUPT);

    pthread_t hilo_dispatch, hilo_interrupt, hilo_io;

    pthread_create(&hilo_dispatch, NULL, atender_dispatch, (void*)&server_dispatch);
    pthread_create(&hilo_interrupt, NULL, atender_interrupt, (void*)&server_interrupt);
    pthread_create(&hilo_io, NULL, atender_io, (void*)&server_io);


    pthread_join(hilo_dispatch, NULL);
    pthread_join(hilo_interrupt, NULL);
    pthread_join(hilo_io, NULL);

    //probando planificacion fifo con listas enlazadas
    inicializar_colas_planificacion();     

    for (int i = 1; i <= 3; i++) {          // Creo 3 procesos con el pcb de ejemplo (armo lista enlazada) y admito 3 procesos
        pcb* p = crear_pcb(i);
        list_add(cola_new, p);
        /* verifico que hay memoria disponible para pasar de NEW a READY, 
        if (!memoria_disponible(p->memoria_requerida)) {
            mover_proceso(cola_new, cola_suspended_ready, p, SUSPENDED_READY);
            continue;
        } */
        mover_proceso(cola_new, cola_ready, p, READY);      //el planificador de largo plazo lo admitiria a ready
    }

    planificador_fifo();
    destruir_colas_planificacion();
    
   
    // Finalización
    log_info(logger_kernel, "Finalizando Kernel");
    log_destroy(logger_kernel);
    close(conexion_memoria);
    close(server_dispatch);
    close(server_interrupt);
    close(server_io);
    return 0;
}
