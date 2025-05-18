#include "utilsKernel.h"


// Carga del archivo de configuración
config_kernel cargar_config_kernel(){
    config = config_create("./kernel.config");
    config_kernel cfg;

    cfg.IP_MEMORIA = config_get_string_value(config, "IP_MEMORIA");
    cfg.PUERTO_MEMORIA = config_get_string_value(config, "PUERTO_MEMORIA");
    cfg.IP_KERNEL = config_get_string_value(config, "IP_KERNEL");
    cfg.PUERTO_KERNEL_DISPATCH = config_get_string_value(config, "PUERTO_ESCUCHA_DISPATCH");
    cfg.PUERTO_KERNEL_INTERRUPT = config_get_string_value(config, "PUERTO_ESCUCHA_INTERRUPT");
    cfg.PUERTO_IO = config_get_string_value(config, "PUERTO_ESCUCHA_IO");
    cfg.LOG_LEVEL = config_get_string_value(config, "LOG_LEVEL");
    cfg.ALGORITMO_INGRESO_A_READY = config_get_string_value(config, "ALGORITMO_INGRESO_A_READY");

    return cfg;
}

void* atender_dispatch(void* ptr_socket){
    int server_dispatch = *(int*)ptr_socket;
    int cliente_cpu_dispatch = esperar_cliente(server_dispatch, logger_kernel);

    recibirHandshake(2, 1, cliente_cpu_dispatch);
    //handshake_recibidos(2, cliente_cpu_dispatch);  // CPU
    //enviar_handshake(cliente_cpu_dispatch, 1);
    log_info(logger_kernel, "Conexión recibida en DISPATCH de CPU: socket %d", cliente_cpu_dispatch);

    return NULL;
}

void* atender_interrupt(void* ptr_socket){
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
    printf(" proceso PID %d creado en estado NEW\n", nuevo_pcb->pid);
    return nuevo_pcb;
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



void inicializar_colas_planificacion() {
    cola_new = list_create();
    cola_ready = list_create();
    cola_exec = list_create();
    cola_blocked = list_create();
    cola_suspended_ready = list_create();
    cola_suspended_blocked = list_create();
    cola_exit = list_create();
}
void inicializar_colas_mutex_planificacion(){
    pthread_mutex_init(&mutex_cola_new, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_suspended_ready, NULL);
}

void destruir_colas_planificacion() {
    list_destroy_and_destroy_elements(cola_new, free); // libera la lista y su contenido (los pcb*)
    list_destroy_and_destroy_elements(cola_ready, free);
    list_destroy_and_destroy_elements(cola_exec, free);
    list_destroy_and_destroy_elements(cola_blocked, free);
    list_destroy_and_destroy_elements(cola_suspended_ready, free);
    list_destroy_and_destroy_elements(cola_suspended_blocked, free);
    list_destroy_and_destroy_elements(cola_exit, free);
}
void destruir_colas_mutex_planificacion(){
    pthread_mutex_destroy(&mutex_cola_new);
    pthread_mutex_destroy(&mutex_cola_ready);
    pthread_mutex_destroy(&mutex_cola_suspended_ready);
} 

void destruir_semaforos(){
    sem_destroy(&sem_procesos_en_new_o_suspended_ready);
}

//mover proceso de una lista a otra
void mover_proceso(t_list* origen, t_list* destino, pcb* proceso, estado_proceso nuevo_estado) {
    if (proceso->estado_actual == nuevo_estado) return; // evita transiciones inválidas
    
    if (origen != NULL) {
        list_remove_element(origen, proceso);
    }  // lo elimina de origen
    list_add(destino, proceso);                // lo agrega a destino
    cambiar_estado(proceso, nuevo_estado);     // cambia estado y actualiza las metricas
}

bool memoria_disponible(int memoria_requerida) { //para enviar un paquete con la memoria requerida de un proceso a memoria y esperar respuesta
    /*
    // creo el paquete
    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = SOLICITAR_MEMORIA;

    // agrego el int memoria_requerida al paquete
    agregar_a_paquete(paquete, &memoria_requerida, sizeof(int));

    // envio el paquete
    enviar_paquete(paquete, conexion_memoria, logger_kernel);

    // libero memoria del paquete
    eliminar_paquete(paquete);

    // espero la respuesta de memoria (int 1 = disponible, 0 = no disponible)
    int respuesta; // mi buffer donde guardo la respuesta recibida de memoria
    recv(conexion_memoria, &respuesta, sizeof(int), 0);

    log_info(logger_kernel, "Respuesta de memoria: %s", respuesta == 1 ? "Disponible" : "No disponible");

    return respuesta == 1;
    */
   return true;
    
}

void* planificador_largo_plazo(void* arg) {
    config_kernel config = *((config_kernel*)arg);
    
    while (1) {
        // Espera hasta que haya procesos en NEW o SUSPENDED_READY
        sem_wait(&sem_procesos_en_new_o_suspended_ready);

        pthread_mutex_lock(&mutex_cola_suspended_ready);

        // Prioridad: pasar de SUSPENDED_READY a READY
        while (!list_is_empty(cola_suspended_ready)) {
            pcb* p = list_get(cola_suspended_ready, 0);
            if (memoria_disponible(p->memoria_requerida)) {
                list_remove(cola_suspended_ready, 0);
                pthread_mutex_unlock(&mutex_cola_suspended_ready);

                pthread_mutex_lock(&mutex_cola_ready);
                mover_proceso(NULL, cola_ready, p, READY);
                pthread_mutex_unlock(&mutex_cola_ready);

                pthread_mutex_lock(&mutex_cola_suspended_ready);
            } else {
                break;  // no hay memoria
            }
        }

        // Si aun hay procesos en SUSP_READY, no sigo con NEW
        if (!list_is_empty(cola_suspended_ready)) {
            pthread_mutex_unlock(&mutex_cola_suspended_ready);
            continue;
        }
        pthread_mutex_unlock(&mutex_cola_suspended_ready);

        // Algoritmo FIFO
        pthread_mutex_lock(&mutex_cola_new);

        if (strcmp(config.ALGORITMO_INGRESO_A_READY, "FIFO") == 0) {
            if (!list_is_empty(cola_new)) {
                pcb* p = list_get(cola_new, 0);
                if (memoria_disponible(p->memoria_requerida)) {
                    list_remove(cola_new, 0);
                    pthread_mutex_unlock(&mutex_cola_new);

                    pthread_mutex_lock(&mutex_cola_ready);
                    mover_proceso(NULL, cola_ready, p, READY);
                    pthread_mutex_unlock(&mutex_cola_ready);
                } else {
                    pthread_mutex_unlock(&mutex_cola_new);
                }
            } else {
                pthread_mutex_unlock(&mutex_cola_new);
            }
        }

        // Algoritmo proceso mas chico primero
        if (strcmp(config.ALGORITMO_INGRESO_A_READY, "PROCESO_MAS_CHICO_PRIMERO") == 0) {
            
            // Repite mientras haya procesos en NEW
            while (!list_is_empty(cola_new)) {
                int index_min = -1;
                pcb* pcb_min = NULL;

                // Busca el proceso con menor memoria requerida
                for (int i = 0; i < list_size(cola_new); i++) {
                    pcb* p = list_get(cola_new, i);

                    // Si no hay memoria suficiente, lo saltea
                    if (!memoria_disponible(p->memoria_requerida))
                        continue;

                    // Si es el primero o tiene menos memoria que el actual minimo, lo guarda
                    if (pcb_min == NULL || p->memoria_requerida < pcb_min->memoria_requerida) {
                        pcb_min = p;
                        index_min = i;
                    }
                }

                // Si no encontro ninguno que entre en memoria, termina
                if (pcb_min == NULL)
                    break;

                // Lo remueve de NEW
                list_remove(cola_new, index_min);
                pthread_mutex_unlock(&mutex_cola_new);

                // Lo mueve a READY
                pthread_mutex_lock(&mutex_cola_ready);
                mover_proceso(NULL, cola_ready, pcb_min, READY);
                pthread_mutex_unlock(&mutex_cola_ready);

                // Retoma el acceso a NEW (por si hay mas)
                pthread_mutex_lock(&mutex_cola_new);
            }
            
            // Libera el mutex de la cola NEW al salir del algoritmo
            pthread_mutex_unlock(&mutex_cola_new);

        }
    }
    return NULL;
}
