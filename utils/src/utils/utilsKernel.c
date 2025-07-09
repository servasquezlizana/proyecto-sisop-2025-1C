#include "utilsKernel.h"
#define SOLICITAR_MEMORIA 1

config_kernel config_kernel_global; // Definición de la variable global

// Carga la configuración del kernel desde el archivo kernel.config
config_kernel cargar_config_kernel() {
    t_config* config = config_create("./kernel.config");
    config_kernel cfg;

    cfg.IP_MEMORIA = config_get_string_value(config, "IP_MEMORIA");
    cfg.PUERTO_MEMORIA = config_get_string_value(config, "PUERTO_MEMORIA");
    cfg.IP_KERNEL = config_get_string_value(config, "IP_KERNEL");
    cfg.PUERTO_KERNEL_DISPATCH = config_get_string_value(config, "PUERTO_ESCUCHA_DISPATCH");
    cfg.PUERTO_KERNEL_INTERRUPT = config_get_string_value(config, "PUERTO_ESCUCHA_INTERRUPT");
    cfg.PUERTO_IO = config_get_string_value(config, "PUERTO_ESCUCHA_IO");
    cfg.LOG_LEVEL = config_get_string_value(config, "LOG_LEVEL");
    cfg.ALGORITMO_INGRESO_A_READY = config_get_string_value(config, "ALGORITMO_INGRESO_A_READY");
    cfg.ALGORITMO_CORTO_PLAZO = config_get_string_value(config, "ALGORITMO_CORTO_PLAZO");
    cfg.ESTIMACION_INICIAL = config_get_double_value(config, "ESTIMACION_INICIAL");
    cfg.ALPHA = config_get_double_value(config, "ALFA");

    config_kernel_global = cfg; // Asigna a la variable global

    return cfg;
}

// Atiende las conexiones de DISPATCH de CPU
void* atender_dispatch(void* ptr_socket){
    int server_dispatch = *(int*)ptr_socket;
    cliente_cpu_dispatch = esperar_cliente(server_dispatch, logger_kernel);

    recibirHandshake(2, 1, cliente_cpu_dispatch);
    log_info(logger_kernel, "Conexión recibida en DISPATCH de CPU: socket %d", cliente_cpu_dispatch);

    while (1) {
        int pid;
        int motivo;

        // Recibe el PID y el motivo (EXIT o IO) desde la CPU
        int bytes = recv(cliente_cpu_dispatch, &pid, sizeof(int), MSG_WAITALL);
        if (bytes <= 0) break;
        recv(cliente_cpu_dispatch, &motivo, sizeof(int), MSG_WAITALL);

        // Maneja el motivo recibido
        if (motivo == 0) { // 0: EXIT
            pthread_mutex_lock(&mutex_cola_exec);
            pcb* proceso = buscar_y_remover_de_exec(pid);
            pthread_mutex_unlock(&mutex_cola_exec);

            cambiar_estado(proceso, EXIT);
            log_info(logger_kernel, "## (%d) Finalizó y pasó a EXIT", pid);
        } else if (motivo == 1) { // 1: IO
            // Reenvía el pedido de IO al módulo IO
            int tiempo = 3;
            send(cliente_io_global, &pid, sizeof(int), 0);
            send(cliente_io_global, &tiempo, sizeof(int), 0);
        }
    }

    return NULL;
}

// Atiende las conexiones de INTERRUPT de CPU
void* atender_interrupt(void* ptr_socket){
    int server_interrupt = *(int*)ptr_socket;
    int cliente_cpu_interrupt = esperar_cliente(server_interrupt, logger_kernel);
    recibirHandshake(5, 1, cliente_cpu_interrupt);

    // Conexión de interrupciones establecida
    log_info(logger_kernel, "Conexión recibida en INTERRUPT de CPU: socket %d", cliente_cpu_interrupt);

    return NULL;
}

// Atiende las conexiones del módulo IO y gestiona bloqueos de procesos
void* atender_io(void* ptr_socket) {
    int server_io = *(int*)ptr_socket;
    int cliente_io = esperar_cliente(server_io, logger_kernel);
    recibirHandshake(4, 1, cliente_io);
    log_info(logger_kernel, "Conexión recibida de IO: socket %d", cliente_io);

    while (1) {
        int pid;
        int tiempo_bloqueo;

        // Recibe el PID y el tiempo de bloqueo desde el módulo IO
        int bytes = recv(cliente_io, &pid, sizeof(int), 0);
        if (bytes <= 0) break;
        recv(cliente_io, &tiempo_bloqueo, sizeof(int), 0);

        log_info(logger_kernel, "## (%d) Bloqueado por IO %d seg", pid, tiempo_bloqueo);

        // Busca el proceso en EXEC y lo pasa a BLOCKED
        pthread_mutex_lock(&mutex_cola_exec);
        pcb* proceso = NULL;
        for (int i = 0; i < list_size(cola_exec); i++) {
            pcb* p = list_get(cola_exec, i);
            if (p->pid == pid) {
                proceso = p;
                list_remove(cola_exec, i);
                break;
            }
        }
        pthread_mutex_unlock(&mutex_cola_exec);

        if (proceso != NULL) {
            cambiar_estado(proceso, BLOCKED);

            pthread_mutex_lock(&mutex_cola_blocked);
            list_add(cola_blocked, proceso);
            pthread_mutex_unlock(&mutex_cola_blocked);

            // Simula el tiempo de bloqueo por IO
            sleep(tiempo_bloqueo);

            // Al finalizar IO, el proceso vuelve a READY
            pthread_mutex_lock(&mutex_cola_ready);
            mover_proceso(NULL, cola_ready, proceso, READY);
            pthread_mutex_unlock(&mutex_cola_ready);

            log_info(logger_kernel, "## (%d) IO finalizado, vuelve a READY", pid);
        }
    }
    return NULL;
}

// Envía el código de handshake (como int) a un socket
void enviar_handshake(int socket, int codigo_modulo) {
    send(socket, &codigo_modulo, sizeof(int), 0);
}

// Recibe y valida el handshake esperado desde un socket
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

// Crea un nuevo PCB con el PID indicado e inicializa sus métricas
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
    nuevo_pcb->estimacion_anterior = config_kernel_global.ESTIMACION_INICIAL; // Usar la global
    nuevo_pcb->ultima_rafaga_real = 0;
    printf(" proceso PID %d creado en estado NEW\n", nuevo_pcb->pid);
    return nuevo_pcb;
}

// Devuelve el nombre del estado como string
const char* estado_to_string(estado_proceso estado) {
    static const char* nombres[] = {
        "NEW", "READY", "EXEC", "BLOCKED", 
        "SUSPENDED_READY", "SUSPENDED_BLOCKED", "EXIT"
    };
    return nombres[estado];
}

// Cambia el estado de un proceso y actualiza sus métricas de tiempo y cantidad de veces en cada estado
void cambiar_estado(pcb* pcb, estado_proceso nuevo_estado) {
    time_t ahora = time(NULL);
    time_t duracion = ahora - pcb->tiempo_inicio_estado;
    pcb->mt[pcb->estado_actual] += duracion;
    log_info(logger_kernel, "## (%d) Estado: %s → %s", pcb->pid, estado_to_string(pcb->estado_actual), estado_to_string(nuevo_estado));
    pcb->estado_actual = nuevo_estado;
    pcb->tiempo_inicio_estado = ahora;
    pcb->me[nuevo_estado]++;
}

// Imprime las métricas de un proceso (veces y tiempo en cada estado)
void imprimir_metricas(pcb* pcb) {
    static const char* estados[] = {"NEW", "READY", "EXEC", "BLOCKED", "SUSPENDED_READY", "SUSPENDED_BLOCKED", "EXIT"};
    printf("PID: %d\n", pcb->pid);
    for (int i = 0; i < ESTADO_CANTIDAD; i++) {
        printf("Estado %s: %d veces, %llu seg\n", estados[i], pcb->me[i], pcb->mt[i]);
    }
}

// Inicializa todas las colas de planificación
void inicializar_colas_planificacion() {
    cola_new = list_create();
    cola_ready = list_create();
    cola_exec = list_create();
    cola_blocked = list_create();
    cola_suspended_ready = list_create();
    cola_suspended_blocked = list_create();
    cola_exit = list_create();
}

// Inicializa los mutex de las colas principales
void inicializar_colas_mutex_planificacion(){
    pthread_mutex_init(&mutex_cola_new, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_suspended_ready, NULL);
}

// Libera la memoria de todas las colas y sus elementos
void destruir_colas_planificacion() {
    list_destroy_and_destroy_elements(cola_new, free); // libera la lista y su contenido (los pcb*)
    list_destroy_and_destroy_elements(cola_ready, free);
    list_destroy_and_destroy_elements(cola_exec, free);
    list_destroy_and_destroy_elements(cola_blocked, free);
    list_destroy_and_destroy_elements(cola_suspended_ready, free);
    list_destroy_and_destroy_elements(cola_suspended_blocked, free);
    list_destroy_and_destroy_elements(cola_exit, free);
}

// Libera los mutex de las colas principales
void destruir_colas_mutex_planificacion(){
    pthread_mutex_destroy(&mutex_cola_new);
    pthread_mutex_destroy(&mutex_cola_ready);
    pthread_mutex_destroy(&mutex_cola_suspended_ready);
} 

// Libera los semáforos utilizados
void destruir_semaforos(){
    sem_destroy(&sem_procesos_en_new_o_suspended_ready);
}

// Mueve un proceso de una lista a otra y cambia su estado
void mover_proceso(t_list* origen, t_list* destino, pcb* proceso, estado_proceso nuevo_estado) {
    if (proceso->estado_actual == nuevo_estado) return; // evita transiciones inválidas
    
    if (origen != NULL) {
        list_remove_element(origen, proceso);
    }  // lo elimina de origen
    list_add(destino, proceso);                // lo agrega a destino
    cambiar_estado(proceso, nuevo_estado);     // cambia estado y actualiza las metricas
}

// Consulta a memoria si hay espacio disponible para el proceso
bool memoria_disponible(int memoria_requerida) {
    int conexion = crear_conexion(config_kernel_global.IP_MEMORIA, config_kernel_global.PUERTO_MEMORIA, logger_kernel, NULL);
    if (conexion < 0) return false;

    int codigo = SOLICITAR_MEMORIA;
    send(conexion, &codigo, sizeof(int), 0);
    send(conexion, &memoria_requerida, sizeof(int), 0);

    int respuesta;
    recv(conexion, &respuesta, sizeof(int), 0);
    close(conexion);

    log_info(logger_kernel, "Respuesta de memoria: %s", respuesta == 1 ? "Disponible" : "No disponible");
    return respuesta == 1;
}

// Planificador de largo plazo: mueve procesos de NEW/SUSPENDED_READY a READY según el algoritmo configurado
void* planificador_largo_plazo(void* arg) {
    config_kernel config = *((config_kernel*)arg);

    while (1) {
        // Espera hasta que haya procesos en NEW o SUSPENDED_READY
        sem_wait(&sem_procesos_en_new_o_suspended_ready);

        // Prioridad: pasar de SUSPENDED_READY a READY si hay memoria
        pthread_mutex_lock(&mutex_cola_suspended_ready);
        while (!list_is_empty(cola_suspended_ready)) {
            pcb* p = list_get(cola_suspended_ready, 0);
            if (memoria_disponible(p->memoria_requerida)) {
                list_remove(cola_suspended_ready, 0);
                pthread_mutex_unlock(&mutex_cola_suspended_ready);

                pthread_mutex_lock(&mutex_cola_ready);
                mover_proceso(NULL, cola_ready, p, READY);
                pthread_mutex_unlock(&mutex_cola_ready);

                // Señala que hay un proceso listo en READY
                sem_post(&sem_procesos_en_ready);

                // Retoma el lock para seguir revisando SUSPENDED_READY
                pthread_mutex_lock(&mutex_cola_suspended_ready);
            } else {
                // Si no hay memoria para el primero, no sigo
                break;
            }
        }

        // Si aún quedan procesos en SUSPENDED_READY, no sigo con NEW
        if (!list_is_empty(cola_suspended_ready)) {
            pthread_mutex_unlock(&mutex_cola_suspended_ready);
            continue;
        }
        pthread_mutex_unlock(&mutex_cola_suspended_ready);

        // Algoritmo FIFO: pasa el primero de NEW a READY si hay memoria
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

                    // Señala que hay un proceso listo en READY
                    sem_post(&sem_procesos_en_ready);
                } else {
                    pthread_mutex_unlock(&mutex_cola_new);
                }
            } else {
                pthread_mutex_unlock(&mutex_cola_new);
            }
        }

        // Algoritmo "proceso más chico primero": busca el de menor memoria que entre
        if (strcmp(config.ALGORITMO_INGRESO_A_READY, "PROCESO_MAS_CHICO_PRIMERO") == 0) {
            while (!list_is_empty(cola_new)) {
                int index_min = -1;
                pcb* pcb_min = NULL;

                // Busca el proceso con menor memoria requerida que pueda entrar
                for (int i = 0; i < list_size(cola_new); i++) {
                    pcb* p = list_get(cola_new, i);
                    if (!memoria_disponible(p->memoria_requerida))
                        continue;

                    if (pcb_min == NULL || p->memoria_requerida < pcb_min->memoria_requerida) {
                        pcb_min = p;
                        index_min = i;
                    }
                }

                // Si no encontró ninguno que entre en memoria, termina
                if (pcb_min == NULL)
                    break;

                // Lo remueve de NEW y lo pasa a READY
                list_remove(cola_new, index_min);
                pthread_mutex_unlock(&mutex_cola_new);

                pthread_mutex_lock(&mutex_cola_ready);
                mover_proceso(NULL, cola_ready, pcb_min, READY);
                pthread_mutex_unlock(&mutex_cola_ready);

                // Señala que hay un proceso listo en READY
                sem_post(&sem_procesos_en_ready);

                // Retoma el acceso a NEW para seguir buscando
                pthread_mutex_lock(&mutex_cola_new);
            }

            // Libera el mutex de la cola NEW al salir del algoritmo
            pthread_mutex_unlock(&mutex_cola_new);
        }
    }
    return NULL;
}

// Obtiene el índice del proceso con menor estimación de ráfaga (para SJF/SRT)
int obtener_indice_sjf() {
    int index_min = 0;
    double min_estimado = estimar_rafaga(list_get(cola_ready, 0));

    for (int i = 1; i < list_size(cola_ready); i++) {
        pcb* p = list_get(cola_ready, i);
        double est = estimar_rafaga(p);
        if (est < min_estimado) {
            min_estimado = est;
            index_min = i;
        }
    }
    return index_min;
}

// Calcula la estimación de la próxima ráfaga de CPU para un proceso
double estimar_rafaga(pcb* proceso) {
    return config_kernel_global.ALPHA * proceso->ultima_rafaga_real +
           (1 - config_kernel_global.ALPHA) * proceso->estimacion_anterior;
}

// Planificador de corto plazo: selecciona el próximo proceso a ejecutar según el algoritmo configurado
void* planificador_corto_plazo(void* arg) {
    while (1) {
        sem_wait(&sem_procesos_en_ready);

        pthread_mutex_lock(&mutex_cola_ready);
        pcb* p = NULL;

        if (strcmp(config_kernel_global.ALGORITMO_CORTO_PLAZO, "FIFO") == 0) {
            p = list_remove(cola_ready, 0);
        } else if (strcmp(config_kernel_global.ALGORITMO_CORTO_PLAZO, "SJF") == 0 ||
                   strcmp(config_kernel_global.ALGORITMO_CORTO_PLAZO, "SRT") == 0) {
            int idx = obtener_indice_sjf();
            p = list_remove(cola_ready, idx);
        }

        pthread_mutex_unlock(&mutex_cola_ready);

        if (p == NULL) continue;

        pthread_mutex_lock(&mutex_cola_exec);
        list_add(cola_exec, p);
        cambiar_estado(p, EXEC);
        pthread_mutex_unlock(&mutex_cola_exec);

        enviar_a_cpu(p);
    }
    return NULL;
}

// Serializa un PCB para enviarlo por socket
void* serializar_pcb(pcb* proceso, int* bytes) {
    *bytes = sizeof(int) * 2 + sizeof(time_t) + sizeof(int);  // pid, pc, tiempo, memoria
    void* buffer = malloc(*bytes);
    int offset = 0;

    memcpy(buffer + offset, &proceso->pid, sizeof(int));
    offset += sizeof(int);

    memcpy(buffer + offset, &proceso->pc, sizeof(int));
    offset += sizeof(int);

    memcpy(buffer + offset, &proceso->tiempo_inicio_estado, sizeof(time_t));
    offset += sizeof(time_t);

    memcpy(buffer + offset, &proceso->memoria_requerida, sizeof(int));
    offset += sizeof(int);

    return buffer;
}

// Envía un PCB serializado a la CPU por el socket de dispatch
void enviar_a_cpu(pcb* proceso) {
    int size;
    void* buffer = serializar_pcb(proceso, &size);

    send(cliente_cpu_dispatch, buffer, size, 0);
    log_info(logger_kernel, "[DISPATCH] Enviado PCB PID=%d a CPU", proceso->pid);

    free(buffer);
}

// Busca y remueve un proceso de la cola EXEC por PID
pcb* buscar_y_remover_de_exec(int pid) {
    for (int i = 0; i < list_size(cola_exec); i++) {
        pcb* p = list_get(cola_exec, i);
        if (p->pid == pid) {
            return list_remove(cola_exec, i);
        }
    }
    return NULL;
}


// =====================
// Handler de DISPATCH (CPU)
// =====================
void* atender_dispatch(void* ptr_socket) {
    int server_dispatch = *(int*)ptr_socket;
    cliente_cpu_dispatch = esperar_cliente(server_dispatch, logger_kernel);

    recibirHandshake(PROCESSO, 1, cliente_cpu_dispatch);
    log_info(logger_kernel, "Conexión recibida en DISPATCH de CPU: socket %d", cliente_cpu_dispatch);

    while (1) {
        t_operaciones_cpu_kernel cod_op;
        int bytes = recv(cliente_cpu_dispatch, &cod_op, sizeof(t_operaciones_cpu_kernel), MSG_WAITALL);
        if (bytes <= 0) break;

        switch (cod_op) {
            case SYSCALL: {
                int pid, linea;
                recv(cliente_cpu_dispatch, &pid, sizeof(int), MSG_WAITALL);
                recv(cliente_cpu_dispatch, &linea, sizeof(int), MSG_WAITALL);
                log_info(logger_kernel, "SYSCALL recibida de CPU: PID=%d, linea=%d", pid, linea);
                // Lógica de syscall...
                break;
            }
            case NEW_CPU: {
                int id_cpu;
                recv(cliente_cpu_dispatch, &id_cpu, sizeof(int), MSG_WAITALL);
                log_info(logger_kernel, "NEW_CPU recibido: id_cpu=%d", id_cpu);
                int ok = 1;
                send(cliente_cpu_dispatch, &ok, sizeof(int), 0);
                break;
            }
            default:
                log_warning(logger_kernel, "Código de operación desconocido en DISPATCH: %d", cod_op);
                break;
        }
    }
    return NULL;
}

// =====================
// Handler de INTERRUPT (CPU)
// =====================
void* atender_interrupt(void* ptr_socket) {
    int server_interrupt = *(int*)ptr_socket;
    cliente_cpu_interrupt = esperar_cliente(server_interrupt, logger_kernel);
    recibirHandshake(INTERRUPCION, 1, cliente_cpu_interrupt);

    log_info(logger_kernel, "Conexión recibida en INTERRUPT de CPU: socket %d", cliente_cpu_interrupt);

    while (1) {
        t_operaciones_cpu_kernel cod_op;
        int bytes = recv(cliente_cpu_interrupt, &cod_op, sizeof(t_operaciones_cpu_kernel), MSG_WAITALL);
        if (bytes <= 0) break;

        if (cod_op == INTERRUPCION) {
            int pid;
            recv(cliente_cpu_interrupt, &pid, sizeof(int), MSG_WAITALL);
            log_info(logger_kernel, "Interrupción enviada a CPU para PID=%d", pid);
            int ok_pid;
            recv(cliente_cpu_interrupt, &ok_pid, sizeof(int), MSG_WAITALL);
            log_info(logger_kernel, "CPU confirmó interrupción para PID=%d", ok_pid);
        }
    }
    return NULL;
}

// =====================
// Handler de IO
// =====================
void* atender_io(void* ptr_socket) {
    int server_io = *(int*)ptr_socket;
    cliente_io_global = esperar_cliente(server_io, logger_kernel);
    recibirHandshake(IO_SOLICITUD, 1, cliente_io_global);
    log_info(logger_kernel, "Conexión recibida de IO: socket %d", cliente_io_global);

    while (1) {
        t_operaciones_kernel_io cod_op;
        int bytes = recv(cliente_io_global, &cod_op, sizeof(t_operaciones_kernel_io), MSG_WAITALL);
        if (bytes <= 0) break;

        if (cod_op == IO_SOLICITUD) {
            int pid, sleeping_time;
            recv(cliente_io_global, &pid, sizeof(int), MSG_WAITALL);
            recv(cliente_io_global, &sleeping_time, sizeof(int), MSG_WAITALL);
            log_info(logger_kernel, "IO finalizó para PID=%d, sleeping_time=%d", pid, sleeping_time);
            // Lógica para desbloquear proceso...
        }
    }
    return NULL;
}

// =====================
// Planificador Mediano Plazo
// =====================
void* planificador_mediano_plazo(void* arg) {
    while (1) {
        sem_wait(&sem_procesos_en_blocked);

        pthread_mutex_lock(&mutex_cola_blocked);
        for (int i = 0; i < list_size(cola_blocked); i++) {
            pcb* p = list_get(cola_blocked, i);

            time_t ahora = time(NULL);
            if (difftime(ahora, p->tiempo_inicio_estado) > 5) {
                list_remove(cola_blocked, i);
                pthread_mutex_unlock(&mutex_cola_blocked);

                pthread_mutex_lock(&mutex_cola_suspended_blocked);
                mover_proceso(NULL, cola_suspended_blocked, p, SUSPENDED_BLOCKED);
                pthread_mutex_unlock(&mutex_cola_suspended_blocked);

                log_info(logger_kernel, "## (%d) Suspendido por bloqueo prolongado", p->pid);

                pthread_mutex_lock(&mutex_cola_blocked);
                i--;
            }
        }
        pthread_mutex_unlock(&mutex_cola_blocked);

        pthread_mutex_lock(&mutex_cola_suspended_blocked);
        for (int i = 0; i < list_size(cola_suspended_blocked); i++) {
            pcb* p = list_get(cola_suspended_blocked, i);
            // Aquí deberías agregar lógica real de IO finalizado
            if (0) {
                list_remove(cola_suspended_blocked, i);
                pthread_mutex_unlock(&mutex_cola_suspended_blocked);

                pthread_mutex_lock(&mutex_cola_suspended_ready);
                mover_proceso(NULL, cola_suspended_ready, p, SUSPENDED_READY);
                pthread_mutex_unlock(&mutex_cola_suspended_ready);

                sem_post(&sem_procesos_en_new_o_suspended_ready);

                pthread_mutex_lock(&mutex_cola_suspended_blocked);
                i--;
            }
        }
        pthread_mutex_unlock(&mutex_cola_suspended_blocked);

        sleep(1);
    }
    return NULL;
}


