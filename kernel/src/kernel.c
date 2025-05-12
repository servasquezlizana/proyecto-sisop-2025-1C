#include <stdio.h>
#include <pthread.h>
#include <utils/utils.h> 
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utilsKernel.h>
#include <time.h>
#include <stdint.h>
#include <commons/collections/list.h>

t_log* logger_kernel;
t_config* config;

typedef struct {
    char* IP_MEMORIA;
    char* PUERTO_MEMORIA;
    char* IP_KERNEL;
    char* PUERTO_KERNEL_DISPATCH;
    char* PUERTO_KERNEL_INTERRUPT;
    char* PUERTO_IO;
    char* LOG_LEVEL;
} config_kernel;

// Carga del archivo de configuración
config_kernel cargar_config_kernel() {
    config = config_create("./kernel.config");
    config_kernel cfg;

    cfg.IP_MEMORIA = config_get_string_value(config, "IP_MEMORIA");
    cfg.PUERTO_MEMORIA = config_get_string_value(config, "PUERTO_MEMORIA");
    cfg.IP_KERNEL = config_get_string_value(config, "IP_KERNEL");
    cfg.PUERTO_KERNEL_DISPATCH = config_get_string_value(config, "PUERTO_ESCUCHA_DISPATCH");
    cfg.PUERTO_KERNEL_INTERRUPT = config_get_string_value(config, "PUERTO_ESCUCHA_INTERRUPT");
    cfg.PUERTO_IO = config_get_string_value(config, "PUERTO_ESCUCHA_IO");
    cfg.LOG_LEVEL = config_get_string_value(config, "LOG_LEVEL");

    return cfg;
}

void* atender_dispatch(void* ptr_socket) {
    int server_dispatch = *(int*)ptr_socket;
    int cliente_cpu_dispatch = esperar_cliente(server_dispatch, logger_kernel);

    recibirHandshake(2, 1, cliente_cpu_dispatch);
    //handshake_recibidos(2, cliente_cpu_dispatch);  // CPU
    //enviar_handshake(cliente_cpu_dispatch, 1);
    log_info(logger_kernel, "Conexión recibida en DISPATCH de CPU: socket %d", cliente_cpu_dispatch);
    // Ejemplo simplificado de recibir PCB y manejar syscall I/O
    t_paquete* paquete = recibir_paquete(cliente_cpu_dispatch);
    if (paquete->codigo_operacion == SYSCALL_IO) {
        pcb* p = deserializar_pcb(paquete->buffer); // Necesitás una función para esto
        mover_proceso(cola_exec, cola_blocked, p, BLOCKED);

        // Simular que termina el IO después de un tiempo
        sleep(3);
        mover_proceso(cola_blocked, cola_ready, p, READY);
    }
    if (paquete->codigo_operacion == PROCESO_EXIT) {
        pcb* p = deserializar_pcb(paquete->buffer);
        mover_proceso(cola_exec, cola_exit, p, EXIT); // ya hace DELETE a Memoria si agregaste eso
        imprimir_metricas(p);
    }
    
    return NULL;
}



void* atender_interrupt(void* ptr_socket) {
    int server_interrupt = *(int*)ptr_socket;
    int cliente_cpu_interrupt = esperar_cliente(server_interrupt, logger_kernel);
    recibirHandshake(5, 1, cliente_cpu_interrupt);

    //handshake_recibidos(5, cliente_cpu_interrupt);  // CPU
    //enviar_handshake(cliente_cpu_interrupt, 1);
    log_info(logger_kernel, "Conexión recibida en INTERRUPT de CPU: socket %d", cliente_cpu_interrupt);

    return NULL;
}

void* atender_io(void* ptr_socket) {
    int server_io = *(int*)ptr_socket;
    int cliente_io = esperar_cliente(server_io, logger_kernel);
    recibirHandshake(4, 1, cliente_io);

   // handshake_recibidos(4, cliente_io);  // IO
    //enviar_handshake(cliente_io, 1);
    log_info(logger_kernel, "Conexión recibida de IO: socket %d", cliente_io);

    return NULL;
}

// Envía el código de handshake (como int)
void enviar_handshake(int socket, int codigo_modulo) {
    send(socket, &codigo_modulo, sizeof(int), 0);
}

// Recibe handshake esperado (y valida que sea correcto)
void handshake_recibidos(int codigo_esperado, int socket) {
    int codigo_recibido;
    int bytes_recibidos = recv(socket, &codigo_recibido, sizeof(int), MSG_WAITALL);

    if (bytes_recibidos <= 0) {
        log_error(logger_kernel, "Error en handshake: no se pudo recibir nada del socket %d", socket);
        close(socket);
        exit(EXIT_FAILURE);
    }

    if (codigo_recibido != codigo_esperado) {
        log_error(logger_kernel, "Handshake inválido. Esperado %d, recibido %d", codigo_esperado, codigo_recibido);
        close(socket);
        exit(EXIT_FAILURE);
    }

    log_info(logger_kernel, "Handshake exitoso con código %d en socket %d", codigo_recibido, socket);
}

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
    //int memoria_requerida;
    //double estimacion_rafaga; // para SJF
} pcb;

pcb* crear_pcb(unsigned int pid);
void cambiar_estado(pcb* pcb, estado_proceso nuevo_estado);
void imprimir_metricas(pcb* pcb);

pcb* crear_pcb(unsigned int pid) {
    pcb* nuevo_pcb = malloc(sizeof(pcb));
    if (!nuevo_pcb) {
        perror("malloc fallo");
        exit(1);
    }
    nuevo_pcb->pid = pid;
    nuevo_pcb->pc = 0;
    nuevo_pcb->estado_actual = NEW;
    nuevo_pcb->tiempo_inicio_estado = time(NULL);
    for (int i = 0; i < ESTADO_CANTIDAD; i++) {
        nuevo_pcb->me[i] = 0;
        nuevo_pcb->mt[i] = 0;
    }
    nuevo_pcb->me[NEW]++;
    enviar_init_a_memoria(conexion_memoria, nuevo_pcb->pid);
    printf(" proceso PID %d creado en estado NEW\n", nuevo_pcb->pid);
    return nuevo_pcb;
}

void enviar_init_a_memoria(int socket_memoria, int pid) {
    t_paquete* paquete = crear_paquete(INIT);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria);
    eliminar_paquete(paquete);
}

const char* estado_to_string(estado_proceso estado) {
    static const char* nombres[] = {
        "NEW", "READY", "EXEC", "BLOCKED", 
        "SUSPENDED_READY", "SUSPENDED_BLOCKED", "EXIT"
    };
    return nombres[estado];
}

void cambiar_estado(pcb* pcb, estado_proceso nuevo_estado) {
    time_t ahora = time(NULL);
    time_t duracion = ahora - pcb->tiempo_inicio_estado;
    pcb->mt[pcb->estado_actual] += duracion;
    printf(" Cambio de estado del proceso PID %d: %s → %s\n", pcb->pid, estado_to_string(pcb->estado_actual), estado_to_string(nuevo_estado));
    pcb->estado_actual = nuevo_estado;
    pcb->tiempo_inicio_estado = ahora;
    pcb->me[nuevo_estado]++;
}

void imprimir_metricas(pcb* pcb) {
    static const char* estados[] = {"NEW", "READY", "EXEC", "BLOCKED", "SUSPENDED_READY", "SUSPENDED_BLOCKED", "EXIT"};
    printf("PID: %d\n", pcb->pid);
    for (int i = 0; i < ESTADO_CANTIDAD; i++) {
        printf("Estado %s: %d veces, %llu seg\n", estados[i], pcb->me[i], pcb->mt[i]);
    }
}

//usamos listas para los planificadores

t_list* cola_new;                // procesos recién creados
t_list* cola_ready;             // listos para ejecutar
t_list* cola_exec;              // ejecutando (puede ser solo un puntero si tenés 1 CPU)
t_list* cola_blocked;           // bloqueados esperando I/O
t_list* cola_suspended_ready;   // listos pero suspendidos
t_list* cola_suspended_blocked; // bloqueados y suspendidos
t_list* cola_exit;              // finalizados

void inicializar_colas_planificacion() {
    cola_new = list_create();
    cola_ready = list_create();
    cola_exec = list_create();
    cola_blocked = list_create();
    cola_suspended_ready = list_create();
    cola_suspended_blocked = list_create();
    cola_exit = list_create();
}

void destruir_colas_planificacion() {
    list_destroy_and_destroy_elements(cola_new, free);
    list_destroy_and_destroy_elements(cola_ready, free);
    list_destroy_and_destroy_elements(cola_exec, free);
    list_destroy_and_destroy_elements(cola_blocked, free);
    list_destroy_and_destroy_elements(cola_suspended_ready, free);
    list_destroy_and_destroy_elements(cola_suspended_blocked, free);
    list_destroy_and_destroy_elements(cola_exit, free);
} // libera la lista y su contenido (los pcb*)

//mover proceso de una lista a otra
void mover_proceso(t_list* origen, t_list* destino, pcb* proceso, estado_proceso nuevo_estado) {
    if (origen != NULL) {
        list_remove_element(origen, proceso);
    }  // lo elimina de origen
    list_add(destino, proceso);                // lo agrega a destino
    cambiar_estado(proceso, nuevo_estado);     // cambia estado y actualiza las metricas
    if (nuevo_estado == EXIT) {
        enviar_delete_a_memoria(conexion_memoria, proceso->pid);
    }
}



void enviar_delete_a_memoria(int socket_memoria, int pid) {
    t_paquete* paquete = crear_paquete(DELETE);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria);
    eliminar_paquete(paquete);
}


void planificador_fifo() {
    while (1) {
        if (!list_is_empty(cola_ready)) {
            pcb* p = list_remove(cola_ready, 0); // elimina y retorna el primer proceso en ready
            cambiar_estado(p, EXEC);             // cambio su estado a exec 
            list_add(cola_exec, p);              // lo agrego al final de cola exec

            printf("ejecutando proceso PID %d\n", p->pid);
            enviar_pcb_a_cpu(cliente_cpu_dispatch, p);
            sleep(2);                           // sleep simula una rafaga de CPU

            /* verifico si el proceso debe bloquearse por I/O, supongo que depende del pid que nos envia I/O
            if (espera_io) {
                 mover_proceso(cola_exec, cola_blocked, p, BLOCKED);
            } */

            list_remove_element(cola_exec, p);  // sacarlo de EXEC

            mover_proceso(NULL, cola_exit, p, EXIT); // x ahora, lo terminamos directamente pero podria ir a BLOCKED

            printf("proceso PID %d finalizado, paso a EXIT\n", p->pid);
        } else {
            sleep(1);
        }
    }
}

void enviar_pcb_a_cpu(int socket_dispatch, pcb* proceso) {
    t_paquete* paquete = crear_paquete(PCB_A_CPU); // Definí este `op_code`
    agregar_a_paquete(paquete, &(proceso->pid), sizeof(unsigned int));
    agregar_a_paquete(paquete, &(proceso->pc), sizeof(unsigned int));
    // Agregá más datos si es necesario

    enviar_paquete(paquete, socket_dispatch);
    eliminar_paquete(paquete);
}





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
