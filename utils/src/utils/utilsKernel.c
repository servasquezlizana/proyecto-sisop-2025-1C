#include "utilsKernel.h"
#define SOLICITAR_MEMORIA 1


// VARIABLES GLOBALES

// Configuración global del kernel
config_kernel config_kernel_global;

// Contador global de PID
int contador_pid = 0;

// Lista temporal de sockets INTERRUPT no asociados
t_list* sockets_interrupt_pendientes;

// Variable para el config (para poder liberarlo al final)
extern t_config* config_global_ptr;


// FUNCIONES DE CONFIGURACIÓN Y HANDSHAKE

// Carga la configuración del kernel desde el archivo kernel.config
config_kernel cargar_config_kernel() {
    t_config* config = config_create("./kernel.config");
    config_global_ptr = config; // Guardar para liberar al final
    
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
    cfg.TIEMPO_SUSPENSION = config_get_double_value(config, "TIEMPO_SUSPENSION");
    
    config_kernel_global = cfg;
    return cfg;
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

// FUNCIONES DE INICIALIZACIÓN Y DESTRUCCIÓN DE COLAS Y LISTAS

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

// Inicializa la lista de dispositivos io
void inicializar_lista_dispositivos_io(){
    dispositivos_io = list_create();
}

// Inicializa el mutex para la lista de dispositivos io
void inicializar_lista_mutex_dispositivos_io(){
    pthread_mutex_init(&mutex_lista_dispositivos_io, NULL);
}

// Inicializa la lista de cpus
void inicializar_lista_cpus(){
    lista_cpus = list_create();
}

// Inicializa el mutex para la lista de cpus
void inicializar_lista_mutex_cpus(){
    pthread_mutex_init(&mutex_lista_cpus, NULL);
}

// Inicializa la lista de asignaciones de CPU a procesos
void inicializar_lista_asignacion_cpus(){
    asignaciones_cpu = list_create();
}

// Inicializa los mutex de las colas principales
void inicializar_colas_mutex_planificacion(){
    pthread_mutex_init(&mutex_cola_new, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_suspended_ready, NULL);
}

// Libera la memoria de todas las colas y sus elementos
void destruir_colas_planificacion() {
    list_destroy_and_destroy_elements(cola_new, free);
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

// Libera la lista y el mutex de dispositivos IO
void destruir_lista_y_mutex_dispositivos_io(){
    pthread_mutex_destroy(&mutex_lista_dispositivos_io);
    list_destroy_and_destroy_elements(dispositivos_io, liberar_dispositivo_io);
}

// Libera los semáforos utilizados
void destruir_semaforos(){
    sem_destroy(&sem_procesos_en_new_o_suspended_ready);
    sem_destroy(&sem_procesos_en_blocked);
    sem_destroy(&sem_procesos_en_ready);
}

// FUNCIONES DE PCB Y ESTADOS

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
    nuevo_pcb->estimacion_anterior = config_kernel_global.ESTIMACION_INICIAL;
    nuevo_pcb->ultima_rafaga_real = 0;
    log_info(logger_kernel, "## (%d) Se crea el proceso - Estado: NEW", nuevo_pcb->pid);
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
    log_info(logger_kernel, "## (%d) Pasa del estado %s al estado %s", pcb->pid, estado_to_string(pcb->estado_actual), estado_to_string(nuevo_estado));
    pcb->estado_actual = nuevo_estado;
    pcb->tiempo_inicio_estado = ahora;
    pcb->me[nuevo_estado]++;
}

// Imprime las métricas de un proceso (veces y tiempo en cada estado)
void imprimir_metricas(pcb* pcb) {
    static const char* estados[] = {"NEW", "READY", "EXEC", "BLOCKED", "SUSPENDED_READY", "SUSPENDED_BLOCKED", "EXIT"};
    log_info(logger_kernel, "## (%d) - Métricas de estado:", pcb->pid);
    for (int i = 0; i < ESTADO_CANTIDAD; i++) {
        log_info(logger_kernel, "Estado %s: %d veces, %llu seg", estados[i], pcb->me[i], pcb->mt[i]);
    }
}

// FUNCIONES DE COLAS Y SINCRONIZACIÓN

// Mueve un proceso de una lista a otra y cambia su estado
void mover_proceso(t_list* origen, t_list* destino, pcb* proceso, estado_proceso nuevo_estado) {
    if (proceso->estado_actual == nuevo_estado) return;
    if (origen != NULL) {
        list_remove_element(origen, proceso);
    }
    list_add(destino, proceso);
    cambiar_estado(proceso, nuevo_estado);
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

// Busca y remueve un proceso de una lista por PID
pcb* buscar_y_remover_de_lista_por_pid(t_list* lista, int pid) {
    for (int i = 0; i < list_size(lista); i++) {
        pcb* proceso = list_get(lista, i);
        if (proceso->pid == pid) {
            list_remove(lista, i);
            return proceso;
        }
    }
    return NULL;
}

// FUNCIONES DE MEMORIA Y PCB

// Consulta a memoria si hay espacio disponible para el proceso
bool memoria_disponible(int pid, int tamanio) {
    int conexion = crear_conexion(config_kernel_global.IP_MEMORIA, config_kernel_global.PUERTO_MEMORIA, logger_kernel, "memoria");
    if (conexion < 0){
        log_error(logger_kernel, "No se pudo conectar con memoria para consultar espacio disponible..");
        return false;
    }
    
    enviarHandshake(3, 1, conexion);
    int codigo = CONSULTAR_DISPONIBILIDAD_MEMORIA;
    log_info(logger_kernel, "Consultando si hay memoria disponible..");
    
   // Enviar paquete con pid y tamaño del proceso
    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = codigo;
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));

    enviar_paquete(paquete, conexion, logger_kernel);
    eliminar_paquete(paquete);
    
    int respuesta;
    if (recv(conexion, &respuesta, sizeof(int), 0) <= 0) {
        log_error(logger_kernel, "Error al recibir la respuesta de Memoria.");
        close(conexion);
        return false;
    }
    close(conexion);
    if (respuesta != 1) {
        log_error(logger_kernel, "No hay memoria disponible para el proceso PID=%d", pid);
        return false;
    }
    log_info(logger_kernel, "Hay memoria disponible para el proceso PID=%d", pid);
    return true;
}

// Serializa un PCB para enviarlo por socket
void* serializar_pcb(pcb* proceso, int* bytes) {
    *bytes = sizeof(int) * 2;
    void* buffer = malloc(*bytes);
    int offset = 0;
    memcpy(buffer + offset, &(proceso->pid), sizeof(int)); offset += sizeof(int);
    memcpy(buffer + offset, &(proceso->pc), sizeof(int)); offset += sizeof(int);
    return buffer;
}

// Envía un PCB serializado a la CPU por el socket de dispatch
void enviar_a_cpu(pcb* proceso) {
    int size;
    void* buffer = serializar_pcb(proceso, &size);

    inspeccionar_pcb_serializado(buffer, size);

    int cod_op = PROCESSO;

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = cod_op;
    agregar_a_paquete(paquete, buffer, size);

    int socket_destino = -1;
    int id_cpu = -1;

    // Buscar una CPU libre
    pthread_mutex_lock(&mutex_lista_cpus);
    
    // Debug: mostrar estado de todas las CPUs
    log_info(logger_kernel, "[DEBUG] Buscando CPU libre para PID=%d. Total CPUs: %d", proceso->pid, list_size(lista_cpus));
    for (int i = 0; i < list_size(lista_cpus); i++) {
        cpu_conexion* cpu_debug = list_get(lista_cpus, i);
        log_info(logger_kernel, "[DEBUG] CPU %d: ocupada=%s", cpu_debug->id_cpu, cpu_debug->ocupada ? "SI" : "NO");
    }
    
    for (int i = 0; i < list_size(lista_cpus); i++) {
        cpu_conexion* cpu = list_get(lista_cpus, i);
        if (!cpu->ocupada) {
            cpu->ocupada = true;
            socket_destino = cpu->socket_dispatch;
            id_cpu = cpu->id_cpu;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_cpus);

    if (socket_destino == -1) {
        log_error(logger_kernel, "[DISPATCH] No hay CPU libre para enviar el proceso PID=%d", proceso->pid);
        
        // CRÍTICO: Si no hay CPU disponible, volver el proceso a READY
        pthread_mutex_lock(&mutex_cola_exec);
        pcb* proceso_exec = buscar_y_remover_de_exec(proceso->pid);
        pthread_mutex_unlock(&mutex_cola_exec);
        
        if (proceso_exec) {
            pthread_mutex_lock(&mutex_cola_ready);
            list_add_in_index(cola_ready, 0, proceso_exec); // Agregar al frente para que tenga prioridad
            cambiar_estado(proceso_exec, READY);
            log_info(logger_kernel, "[DEBUG] PID=%d devuelto a READY por falta de CPU - esperando CPU disponible", proceso->pid);
            pthread_mutex_unlock(&mutex_cola_ready);
        }
        
        free(buffer);
        eliminar_paquete(paquete);
        return;
    } else {
        // LIMPIAR asignaciones anteriores del mismo PID antes de crear nueva
        pthread_mutex_lock(&mutex_asignaciones);
        
        // Buscar y eliminar asignaciones anteriores de este PID
        for (int i = list_size(asignaciones_cpu) - 1; i >= 0; i--) {
            asignacion_cpu_proceso* asignacion_anterior = list_get(asignaciones_cpu, i);
            if (asignacion_anterior->pid == proceso->pid) {
                list_remove(asignaciones_cpu, i);
                free(asignacion_anterior);
                log_info(logger_kernel, "[DEBUG] Asignación anterior de PID=%d eliminada", proceso->pid);
            }
        }
        
        // Crear nueva asignación PID -> CPU
        asignacion_cpu_proceso* asignacion = malloc(sizeof(asignacion_cpu_proceso));
        asignacion->pid = proceso->pid;
        asignacion->id_cpu = id_cpu;
        list_add(asignaciones_cpu, asignacion);
        
        pthread_mutex_unlock(&mutex_asignaciones);

        enviar_paquete(paquete, socket_destino, logger_kernel);
        log_info(logger_kernel, "[DISPATCH] Enviado PCB PID=%d a CPU %d (socket %d)", proceso->pid, id_cpu, socket_destino);
    }

    eliminar_paquete(paquete);
    free(buffer);
}

// Inspecciona el contenido serializado de un PCB (debug)
void inspeccionar_pcb_serializado(void* buffer, int size) {
    int offset = 0;

    int pid;
    memcpy(&pid, buffer + offset, sizeof(int));
    offset += sizeof(int);
    printf("PID: %d\n", pid);

    int pc;
    memcpy(&pc, buffer + offset, sizeof(int));
    offset += sizeof(int);
    printf("Program Counter: %d\n", pc);

    printf("Tamaño total del buffer: %d, leído: %d\n", size, offset);
}

// Solamente busca un proceso por PID
pcb* buscar_pcb_por_pid(t_list* lista, int pid) {
    for (int i = 0; i < list_size(lista); i++) {
        pcb* proceso = list_get(lista, i);
        if (proceso->pid == pid) {
            return proceso;
        }
    }
    return NULL;
}

// FUNCIONES AUXILIARES PARA LIBERACIÓN DE CPU

// Libera la CPU asignada a un proceso sin eliminar la asignación
void liberar_cpu_de_proceso(int pid) {
    pthread_mutex_lock(&mutex_lista_cpus);
    pthread_mutex_lock(&mutex_asignaciones);

    for (int i = 0; i < list_size(asignaciones_cpu); i++) {
        asignacion_cpu_proceso* asignacion = list_get(asignaciones_cpu, i);
        if (asignacion->pid == pid) {
            for (int j = 0; j < list_size(lista_cpus); j++) {
                cpu_conexion* cpu = list_get(lista_cpus, j);
                if (cpu->id_cpu == asignacion->id_cpu) {
                    cpu->ocupada = false;
                    log_info(logger_kernel, "CPU %d liberada para PID %d", cpu->id_cpu, pid);
                    
                    // Notificar al planificador que hay una CPU disponible
                    // Solo si hay procesos en READY esperando
                    pthread_mutex_lock(&mutex_cola_ready);
                    if (!list_is_empty(cola_ready)) {
                        sem_post(&sem_procesos_en_ready);
                        log_info(logger_kernel, "[DEBUG] CPU liberada - notificando planificador");
                    }
                    pthread_mutex_unlock(&mutex_cola_ready);
                    
                    break;
                }
            }
            break;
        }
    }

    pthread_mutex_unlock(&mutex_asignaciones);
    pthread_mutex_unlock(&mutex_lista_cpus);
}

// Libera la CPU y elimina completamente la asignación de un proceso
void liberar_cpu_y_asignacion_de_proceso(int pid) {
    pthread_mutex_lock(&mutex_lista_cpus);
    pthread_mutex_lock(&mutex_asignaciones);

    for (int i = 0; i < list_size(asignaciones_cpu); i++) {
        asignacion_cpu_proceso* asignacion = list_get(asignaciones_cpu, i);
        if (asignacion->pid == pid) {
            for (int j = 0; j < list_size(lista_cpus); j++) {
                cpu_conexion* cpu = list_get(lista_cpus, j);
                if (cpu->id_cpu == asignacion->id_cpu) {
                    cpu->ocupada = false;
                    log_info(logger_kernel, "CPU %d liberada y asignación eliminada para PID %d", cpu->id_cpu, pid);
                    
                    // Notificar al planificador que hay una CPU disponible
                    pthread_mutex_lock(&mutex_cola_ready);
                    if (!list_is_empty(cola_ready)) {
                        sem_post(&sem_procesos_en_ready);
                        log_info(logger_kernel, "[DEBUG] CPU liberada - notificando planificador");
                    }
                    pthread_mutex_unlock(&mutex_cola_ready);
                    
                    break;
                }
            }
            list_remove(asignaciones_cpu, i);
            free(asignacion);
            break;
        }
    }

    pthread_mutex_unlock(&mutex_asignaciones);
    pthread_mutex_unlock(&mutex_lista_cpus);
}

// PLANIFICADORES

// Planificador de largo plazo: mueve procesos de NEW/SUSPENDED_READY a READY según el algoritmo configurado
void* planificador_largo_plazo(void* arg) {
    config_kernel config = *((config_kernel*)arg);
    while (1) {
        sem_wait(&sem_procesos_en_new_o_suspended_ready);
        // Prioridad: pasar de SUSPENDED_READY a READY si hay memoria
        pthread_mutex_lock(&mutex_cola_suspended_ready);
        while (!list_is_empty(cola_suspended_ready)) {
            pcb* p = list_get(cola_suspended_ready, 0);
            if (memoria_disponible(p->pid, p->memoria_requerida)) {
                list_remove(cola_suspended_ready, 0);
                pthread_mutex_unlock(&mutex_cola_suspended_ready);
                pthread_mutex_lock(&mutex_cola_ready);
                memoria_disponible(p->pid, p->memoria_requerida);
                desuspender_proceso_en_memoria(p->pid, p->memoria_requerida);
                mover_proceso(NULL, cola_ready, p, READY);
                verificar_desalojo_srt(p);
                pthread_mutex_unlock(&mutex_cola_ready);
                sem_post(&sem_procesos_en_ready);
                
                // NO liberar CPU aquí, solo cuando termina el proceso

                pthread_mutex_lock(&mutex_cola_suspended_ready);
            } else {
                break;
            }
        }
        if (!list_is_empty(cola_suspended_ready)) {
            pthread_mutex_unlock(&mutex_cola_suspended_ready);
            continue;
        }
        pthread_mutex_unlock(&mutex_cola_suspended_ready);

        // Algoritmo FIFO
        if (strcmp(config.ALGORITMO_INGRESO_A_READY, "FIFO") == 0) {
            pthread_mutex_lock(&mutex_cola_new);
            if (!list_is_empty(cola_new)) {
                pcb* p = list_get(cola_new, 0);
                log_info(logger_kernel, "[DEBUG LARGO PLAZO] Intentando mover proceso PID=%d de NEW a READY (memoria requerida: %d)", p->pid, p->memoria_requerida);
                
                if (memoria_disponible(p->pid, p->memoria_requerida)) {
                    list_remove(cola_new, 0);
                    int tamanio_cola_new_despues = list_size(cola_new);
                    pthread_mutex_unlock(&mutex_cola_new);

                    pthread_mutex_lock(&mutex_cola_ready);
                    mover_proceso(NULL, cola_ready, p, READY);
                    int tamanio_cola_ready_despues = list_size(cola_ready);
                    log_info(logger_kernel, "[DEBUG LARGO PLAZO] Proceso PID=%d movido de NEW a READY. Cola NEW: %d, Cola READY: %d", 
                            p->pid, tamanio_cola_new_despues, tamanio_cola_ready_despues);
                    
                    verificar_desalojo_srt(p);
                    pthread_mutex_unlock(&mutex_cola_ready);
                    sem_post(&sem_procesos_en_ready);
                    log_info(logger_kernel, "[DEBUG LARGO PLAZO] Semáforo READY notificado para PID=%d", p->pid);
                    
                    // NO liberar CPU aquí, solo cuando termina el proceso

                } else {
                    log_info(logger_kernel, "[DEBUG LARGO PLAZO] NO hay memoria disponible para PID=%d (memoria requerida: %d)", p->pid, p->memoria_requerida);
                    pthread_mutex_unlock(&mutex_cola_new);
                }
            } else {
                log_info(logger_kernel, "[DEBUG LARGO PLAZO] Cola NEW está vacía");
                pthread_mutex_unlock(&mutex_cola_new);
            }
        }
        // Algoritmo "proceso más chico primero"
        if (strcmp(config.ALGORITMO_INGRESO_A_READY, "PROCESO_MAS_CHICO_PRIMERO") == 0) {
            pthread_mutex_lock(&mutex_cola_new);
            while (!list_is_empty(cola_new)) {
                int index_min = -1;
                pcb* pcb_min = NULL;
                for (int i = 0; i < list_size(cola_new); i++) {
                    pcb* p = list_get(cola_new, i);
                    if (!memoria_disponible(p->pid, p->memoria_requerida))
                        continue;
                    if (pcb_min == NULL || p->memoria_requerida < pcb_min->memoria_requerida) {
                        pcb_min = p;
                        index_min = i;
                    }
                }
                if (pcb_min == NULL)
                    break;
                list_remove(cola_new, index_min);
                pthread_mutex_unlock(&mutex_cola_new);

                pthread_mutex_lock(&mutex_cola_ready);
                mover_proceso(NULL, cola_ready, pcb_min, READY);
                verificar_desalojo_srt(pcb_min);
                pthread_mutex_unlock(&mutex_cola_ready);
                sem_post(&sem_procesos_en_ready);
                
                // NO liberar CPU aquí, solo cuando termina el proceso

                pthread_mutex_lock(&mutex_cola_new); //volver a tomarlo para otro ciclo
            }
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
        // Esperar a que haya procesos en READY
        sem_wait(&sem_procesos_en_ready);

        pthread_mutex_lock(&mutex_cola_ready);
        
        // Si no hay procesos en READY, continuar
        if (list_is_empty(cola_ready)) {
            pthread_mutex_unlock(&mutex_cola_ready);
            continue;
        }
        
        pcb* p = NULL;

        // Debug: mostrar cola READY antes de tomar proceso
        log_info(logger_kernel, "[DEBUG] Planificador despertó. Cola READY:");
        for (int i = 0; i < list_size(cola_ready); i++) {
            pcb* proceso_debug = list_get(cola_ready, i);
            log_info(logger_kernel, "[DEBUG] - Posición %d: PID=%d", i, proceso_debug->pid);
        }

        if (strcmp(config_kernel_global.ALGORITMO_CORTO_PLAZO, "FIFO") == 0) {
            // POLÍTICA DE YIELD JUSTO: Si hay muchos procesos en READY, verificar si el primero 
            // es un proceso que acaba de hacer INIT_PROC (para darle chance a los hijos)
            if (list_size(cola_ready) > 1) {
                pcb* primer_proceso = list_get(cola_ready, 0);
                
                // Verificar si hay procesos con PID más alto (hijos) esperando
                bool hay_hijos_esperando = false;
                for (int i = 1; i < list_size(cola_ready); i++) {
                    pcb* proceso_check = list_get(cola_ready, i);
                    if (proceso_check->pid > primer_proceso->pid) {
                        hay_hijos_esperando = true;
                        break;
                    }
                }
                
                // Si el primer proceso es un "padre" y hay hijos esperando, rotar la cola una vez
                if (hay_hijos_esperando && primer_proceso->pid == 0) {
                    log_info(logger_kernel, "[DEBUG] YIELD: PID=0 rotado para dar oportunidad a procesos hijos");
                    pcb* proceso_rotado = list_remove(cola_ready, 0);
                    list_add(cola_ready, proceso_rotado); // Mover al final
                }
            }
            
            p = list_remove(cola_ready, 0);
            if (p) log_info(logger_kernel, "[DEBUG] Planificador FIFO tomó PID=%d", p->pid);

        } else if (strcmp(config_kernel_global.ALGORITMO_CORTO_PLAZO, "SJF") == 0 ||
                    strcmp(config_kernel_global.ALGORITMO_CORTO_PLAZO, "SRT") == 0) {
            int idx = obtener_indice_sjf();
            p = list_remove(cola_ready, idx);
        }

        pthread_mutex_unlock(&mutex_cola_ready);
        if (p == NULL) continue;

        // Lógica especial para SRT: interrumpir si el nuevo proceso tiene menor estimación
        if (strcmp(config_kernel_global.ALGORITMO_CORTO_PLAZO, "SRT") == 0) {
            pthread_mutex_lock(&mutex_cola_exec);
            if (!list_is_empty(cola_exec)) {
                pcb* ejecutando = list_get(cola_exec, 0); // Asumimos 1 proceso en ejecución por CPU

                if (estimar_rafaga(p) < estimar_rafaga(ejecutando)) {
                    log_info(logger_kernel, "Preempción SRT: PID %d interrumpe a PID %d", p->pid, ejecutando->pid);
                    enviar_interrupcion_a_pid(ejecutando->pid);

                    // Reinsertar el nuevo proceso en READY al frente
                    pthread_mutex_lock(&mutex_cola_ready);
                    list_add_in_index(cola_ready, 0, p);
                    pthread_mutex_unlock(&mutex_cola_ready);

                    pthread_mutex_unlock(&mutex_cola_exec);
                    continue;
                }
            }
            pthread_mutex_unlock(&mutex_cola_exec);
        }
        // Verificar CPU libre antes de pasar a EXEC
        int cpu_libre = -1;
        pthread_mutex_lock(&mutex_lista_cpus);
        for (int i = 0; i < list_size(lista_cpus); i++) {
            cpu_conexion* cpu = list_get(lista_cpus, i);
            if (!cpu->ocupada) {
                cpu_libre = cpu->id_cpu;
                break;
            }
        }
        pthread_mutex_unlock(&mutex_lista_cpus);
        if (cpu_libre == -1) {
            // No hay CPU libre, devolver el proceso a READY
            pthread_mutex_lock(&mutex_cola_ready);
            list_add_in_index(cola_ready, 0, p);
            log_info(logger_kernel, "[DEBUG] No hay CPU libre, PID=%d permanece en READY", p->pid);
            pthread_mutex_unlock(&mutex_cola_ready);
            continue;
        }
        // Ahora sí, pasar a EXEC y despachar
        pthread_mutex_lock(&mutex_cola_exec);
        list_add(cola_exec, p);
        cambiar_estado(p, EXEC);
        pthread_mutex_unlock(&mutex_cola_exec);
        enviar_a_cpu(p);
    }
    return NULL;
}

// Planificador Mediano Plazo: suspende procesos bloqueados por mucho tiempo
void* planificador_mediano_plazo(void* arg) {
    while (1) {
        pthread_mutex_lock(&mutex_cola_blocked);
        for (int i = 0; i < list_size(cola_blocked); i++) {
            pcb* p = list_get(cola_blocked, i);
            time_t ahora = time(NULL);
            double tiempo_bloqueado = difftime(ahora, p->tiempo_inicio_estado);
            if (tiempo_bloqueado * 1000 > config_kernel_global.TIEMPO_SUSPENSION) {
                list_remove(cola_blocked, i);
                pthread_mutex_unlock(&mutex_cola_blocked);
                pthread_mutex_lock(&mutex_cola_suspended_blocked);
                mover_proceso(NULL, cola_suspended_blocked, p, SUSPENDED_BLOCKED);
                suspender_proceso_en_memoria(p->pid);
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

// HANDLERS DE SERVICIOS (DISPATCH, INTERRUPT, IO)

// Handler de DISPATCH (CPU): recibe syscalls y operaciones de la CPU
void* atender_dispatch(void* ptr_socket) {
    int server_dispatch = *(int*)ptr_socket;

    while (1) {
        int socket_cpu = esperar_cliente(server_dispatch, logger_kernel);
        if (socket_cpu == -1) {
            log_error(logger_kernel, "Fallo al aceptar conexión DISPATCH");
            continue;
        }

        enviarHandshake(2, 1, socket_cpu);
        log_info(logger_kernel, "Handshake exitoso con CPU DISPATCH (socket %d)", socket_cpu);

        // Recibir paquete NEW_CPU con identificador
        int op_code;
        uint32_t size;
        if (recv(socket_cpu, &op_code, sizeof(int), MSG_WAITALL) <= 0) break;
        if (recv(socket_cpu, &size, sizeof(uint32_t), MSG_WAITALL) <= 0) break;

        char* buffer = malloc(size);
        if (recv(socket_cpu, buffer, size, MSG_WAITALL) <= 0) {
            free(buffer);
            break;
        }

        // Deserializar identificador
        int id_cpu;
        memcpy(&id_cpu, buffer, sizeof(int));
        log_info(logger_kernel, "NEW_CPU recibido: id_cpu=%d (socket %d)", id_cpu, socket_cpu);
        registrar_cpu_dispatch(socket_cpu, id_cpu);
        free(buffer);

        t_paquete* paquete = malloc(sizeof(t_paquete));
        paquete->buffer = malloc(sizeof(t_buffer));
        paquete->buffer->stream = NULL;

        while (1) {
            // Recibir código de operación
            if (recv(socket_cpu, &(paquete->codigo_operacion), sizeof(int), MSG_WAITALL) <= 0)
                break;

            // Recibir tamaño del buffer
            if (recv(socket_cpu, &(paquete->buffer->size), sizeof(uint32_t), MSG_WAITALL) <= 0)
                break;

            // Liberar anterior si existe
            if (paquete->buffer->stream != NULL)
                free(paquete->buffer->stream);

            paquete->buffer->stream = malloc(paquete->buffer->size);
            if (recv(socket_cpu, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL) <= 0)
                break;

            void* streamAux = paquete->buffer->stream;

            switch (paquete->codigo_operacion) {

                case NEW_CPU: {
                    int id_cpu_length = 0;
                    memcpy(&id_cpu_length, streamAux, sizeof(int));
                    streamAux += sizeof(int);

                    char* id_cpu = malloc(id_cpu_length + 1);
                    memcpy(id_cpu, streamAux, id_cpu_length);
                    id_cpu[id_cpu_length] = '\0';

                    log_info(logger_kernel, "NEW_CPU recibido: id_cpu=%s (socket %d)", id_cpu, socket_cpu);
                    free(id_cpu);
                    break;
                }

                case SYSCALL: {
                    int pid, pc, linea_length;
                    memcpy(&pid, streamAux, sizeof(int));
                    streamAux += sizeof(int);

                    memcpy(&pc, streamAux, sizeof(int));
                    streamAux += sizeof(int);

                    memcpy(&linea_length, streamAux, sizeof(int));
                    streamAux += sizeof(int);

                    char* linea = malloc(linea_length + 1);
                    memcpy(linea, streamAux, linea_length);
                    linea[linea_length] = '\0';
                    
                    pthread_mutex_lock(&mutex_cola_exec);
                    pcb* p = buscar_y_remover_de_exec(pid);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    p->pc = pc;

                    if (!p) {
                        log_error(logger_kernel, "No se encontró el PCB en EXEC para PID %d", pid);
                        free(linea);
                        break;
                    }

                    log_info(logger_kernel, "## (%d) - Solicitó syscall", pid);

                    char** partes = string_split(linea, " ");

                    if (strcmp(partes[0], "IO") == 0) {
                        char* dispositivo = partes[1];
                        int tiempo = atoi(partes[2]);

                        t_dispositivo_io* dispositivo_io = buscar_dispositivo_io(dispositivo);

                        if (!dispositivo_io) {
                            log_error(logger_kernel, "## (%d) - Dispositivo IO '%s' no existe. Proceso finalizado.", pid, dispositivo);

                            pthread_mutex_lock(&mutex_cola_exit);
                            list_add(cola_exit, p);
                            cambiar_estado(p, EXIT);
                            pthread_mutex_unlock(&mutex_cola_exit);

                            notificar_finalizacion_a_memoria(p->pid);
                            imprimir_metricas(p);
                            
                        } else {
                            bloquear_por_io(p, dispositivo_io, tiempo);
                        }

                    } else if (strcmp(partes[0], "DUMP_MEMORY") == 0) {
                        if (!solicitar_memory_dump(p->pid, p->memoria_requerida)) {
                            log_error(logger_kernel, "## (%d) - Dump falló. Proceso finalizado.", pid);
                            pthread_mutex_lock(&mutex_cola_exit);
                            list_add(cola_exit, p);
                            cambiar_estado(p, EXIT);
                            pthread_mutex_unlock(&mutex_cola_exit);

                            notificar_finalizacion_a_memoria(p->pid);
                            imprimir_metricas(p);
                        } else {
                            pthread_mutex_lock(&mutex_cola_ready);
                            list_add(cola_ready, p);
                            cambiar_estado(p, READY);
                            pthread_mutex_unlock(&mutex_cola_ready);
                            sem_post(&sem_procesos_en_ready);
                            
                            // Liberar CPU para DUMP_MEMORY
                            liberar_cpu_de_proceso(p->pid);
                            
                        }

                    } else if (strcmp(partes[0], "EXIT") == 0) {
                        pthread_mutex_lock(&mutex_cola_exit);
                        cambiar_estado(p, EXIT);
                        list_add(cola_exit, p);
                        pthread_mutex_unlock(&mutex_cola_exit);

                        imprimir_metricas(p);
                        notificar_finalizacion_a_memoria(p->pid);

                        //Liberar CPU y asignación para proceso terminado
                        liberar_cpu_y_asignacion_de_proceso(p->pid);
                        
                        // Debug: mostrar estado después de terminar proceso
                        debug_mostrar_estado_colas();
                    }else if (strcmp(partes[0], "INIT_PROC") == 0) {
                        char* archivo = partes[1];
                        int tamanio = atoi(partes[2]);
                        crear_nuevo_proceso(archivo, tamanio);

                        // IMPORTANTE: Para INIT_PROC, liberar COMPLETAMENTE la CPU y asignación
                        // Esto garantiza que otros procesos puedan ejecutar antes de que este proceso continúe
                        
                        //liberar_cpu_de_proceso(p->pid);

                        // ESTRATEGIA DE YIELD: Dar oportunidad a procesos hijos
                        // Primero notificar al planificador para que tome los procesos hijos que están en READY
                        int procesos_hijos_en_ready = 0;
                        pthread_mutex_lock(&mutex_cola_ready);
                        for (int i = 0; i < list_size(cola_ready); i++) {
                            pcb* proceso_check = list_get(cola_ready, i);
                            if (proceso_check->pid != p->pid) {
                                procesos_hijos_en_ready++;
                            }
                        }
                        pthread_mutex_unlock(&mutex_cola_ready);

                        // Si hay procesos hijos esperando, usar un delay para darles oportunidad
                        if (procesos_hijos_en_ready > 0) {
                            log_info(logger_kernel, "[DEBUG] Hay %d procesos hijos en READY. PID=%d esperará un poco antes de volver", procesos_hijos_en_ready, p->pid);
                            
                            // Pequeña espera para dar oportunidad a otros procesos
                            usleep(1000); // 1ms de espera
                        }

                        // El proceso debe ir a READY y competir nuevamente por CPU
                        pthread_mutex_lock(&mutex_cola_ready);
                        
                        // Agregar al FINAL de READY para dar oportunidad a otros procesos
                        list_add(cola_ready, p);  
                        log_info(logger_kernel, "[DEBUG] PID=%d agregado al FINAL de READY después de INIT_PROC (cola size: %d)", p->pid, list_size(cola_ready));
                        
                        cambiar_estado(p, READY);
                        
                        // Debug: mostrar orden completo de la cola READY
                        log_info(logger_kernel, "[DEBUG] === Cola READY después de INIT_PROC ===");
                        for (int i = 0; i < list_size(cola_ready); i++) {
                            pcb* proceso_debug = list_get(cola_ready, i);
                            log_info(logger_kernel, "[DEBUG] - Posición %d: PID=%d (estado: %s)", i, proceso_debug->pid, estado_to_string(proceso_debug->estado_actual));
                        }
                        log_info(logger_kernel, "[DEBUG] ===================================");
                        
                        pthread_mutex_unlock(&mutex_cola_ready);
                        
                        // Notificar que hay proceso en READY (CPU ya liberada)
                        sem_post(&sem_procesos_en_ready);
                    }

                    string_array_destroy(partes);
                    free(linea);
                    break;
                }

                default:
                    log_warning(logger_kernel, "Código de operación desconocido en DISPATCH: %d", paquete->codigo_operacion);
                    break;
            }
        }

        log_info(logger_kernel, "CPU en socket %d se desconectó.", socket_cpu);
        close(socket_cpu);
        free(paquete->buffer->stream);
        free(paquete->buffer);
        free(paquete);
    }

    return NULL;
}

// Handler de INTERRUPT (CPU): gestiona interrupciones enviadas a la CPU
void* atender_interrupt(void* ptr_socket) {
    int server_interrupt = *(int*)ptr_socket;

    while (1) {
        int socket_interrupt = esperar_cliente(server_interrupt, logger_kernel);
        if (socket_interrupt == -1) {
            log_error(logger_kernel, "Fallo al aceptar conexión INTERRUPT");
            continue;
        }

        enviarHandshake(5, 1, socket_interrupt);
        log_info(logger_kernel, "Handshake exitoso con CPU INTERRUPT (socket %d)", socket_interrupt);

        // Recibir paquete NEW_CPU con identificador
        int op_code;
        uint32_t size;
        if (recv(socket_interrupt, &op_code, sizeof(int), MSG_WAITALL) <= 0) break;
        if (recv(socket_interrupt, &size, sizeof(uint32_t), MSG_WAITALL) <= 0) break;

        char* buffer = malloc(size);
        if (recv(socket_interrupt, buffer, size, MSG_WAITALL) <= 0) {
            free(buffer);
            break;
        }

        int id_cpu;
        memcpy(&id_cpu, buffer, sizeof(int));
        // Buscar la CPU por identificador y asociar el socket INTERRUPT
        pthread_mutex_lock(&mutex_lista_cpus);
        bool asociado = false;
        for (int i = 0; i < list_size(lista_cpus); i++) {
            cpu_conexion* cpu = list_get(lista_cpus, i);
            if (cpu->id_cpu == id_cpu) {
                cpu->socket_interrupt = socket_interrupt;
                log_info(logger_kernel, "Socket INTERRUPT %d asignado a CPU %d", socket_interrupt, id_cpu);
                asociado = true;
                break;
            }
        }
        pthread_mutex_unlock(&mutex_lista_cpus);

        if (!asociado) {
            interrupt_pendiente* pendiente = malloc(sizeof(interrupt_pendiente));
            pendiente->id_cpu = id_cpu;
            pendiente->socket_interrupt = socket_interrupt;
            pthread_mutex_lock(&mutex_lista_cpus);
            list_add(sockets_interrupt_pendientes, pendiente);
            pthread_mutex_unlock(&mutex_lista_cpus);
            log_warning(logger_kernel, "No se pudo asociar socket INTERRUPT %d a ninguna CPU con id_cpu=%d (guardado para asociación diferida)", socket_interrupt, id_cpu);
        }

        free(buffer);
    }
    return NULL;
}

// Handler de IO: gestiona solicitudes de IO (POR AHORA ES UN DISPOSITIVO SOLO --> CAMBIAR ESO)
void* atender_io(void* ptr_socket) {
    int server_io = *(int*)ptr_socket;

    while(1){
        int cliente_io = esperar_cliente(server_io, logger_kernel);
        enviarHandshake(4, 1, cliente_io);
        log_info(logger_kernel, "Conexión recibida de IO: socket %d", cliente_io);

        // Recibir el nombre del dispositivo
        char* nombreDispositivo = recibir_mensaje_de_io(cliente_io, logger_kernel);
        log_info(logger_kernel, "Recibi nombre del dispositivo: %s", nombreDispositivo);

        // Guardar el dispositivo en la lista
        t_dispositivo_io* disp = malloc(sizeof(t_dispositivo_io));
        disp->nombre = nombreDispositivo;
        disp->socket = cliente_io;
        disp->ocupado = false;     //por default el dispositivo no esta ocupado
        disp->cola_espera = list_create();

        pthread_mutex_lock(&mutex_lista_dispositivos_io);
        list_add(dispositivos_io, disp);
        pthread_mutex_unlock(&mutex_lista_dispositivos_io);

        log_info(logger_kernel, "Registrado dispositivo IO: %s (socket %d)", nombreDispositivo, cliente_io);
    }
    return NULL;
}

// Recibe el nombre del dispositivo IO desde el socket
char* recibir_mensaje_de_io(int socket_cliente, t_log * unLogger){
    int cod_op;
    int size;

    // Leer op_code (lo descartás, pero necesitás leerlo para no desalinear el stream)
    if (recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) <= 0) {
        log_error(unLogger, "Fallo al recibir op_code");
        return NULL;
    }

    // Leer tamaño del buffer
    if (recv(socket_cliente, &size, sizeof(int), MSG_WAITALL) <= 0) {
        log_error(unLogger, "Fallo al recibir size del buffer");
        return NULL;
    }

    // Leer el contenido (char* mensaje)
    char* buffer = malloc(size);
    if (recv(socket_cliente, buffer, size, MSG_WAITALL) <= 0) {
        log_error(unLogger, "Fallo al recibir el contenido del mensaje");
        free(buffer);
        return NULL;
    }

    log_info(unLogger, "Mensaje recibido: %s", buffer);
    return buffer;
}

// Verifica si el dispositivo IO existe
t_dispositivo_io* buscar_dispositivo_io(char* nombre) {
    pthread_mutex_lock(&mutex_lista_dispositivos_io);
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* d = list_get(dispositivos_io, i);
        if (strcmp(d->nombre, nombre) == 0) {
            pthread_mutex_unlock(&mutex_lista_dispositivos_io);
            return d;
        }
    }
    pthread_mutex_unlock(&mutex_lista_dispositivos_io);
    return NULL;
}

// busca OTRO dispositivo (socket distinto)
t_dispositivo_io* buscar_otro_dispositivo_io_activo(char* nombre, int socket_excluido) {
    t_dispositivo_io* encontrado = NULL;

    pthread_mutex_lock(&mutex_lista_dispositivos_io);
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* d = list_get(dispositivos_io, i);
        if (strcmp(d->nombre, nombre) == 0 && d->socket != socket_excluido && d->socket != -1) {
            encontrado = d;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_dispositivos_io);

    return encontrado; // puede ser NULL si no se encontró otro dispositivo
}

// Bloquea el proceso por IO y lo agrega a la cola BLOCKED (si esta ocupado lo manda a una lista de espera de ese io, si no le manda pid y sleepingtime)
void bloquear_por_io(pcb* p, t_dispositivo_io* disp, int tiempo) {

    // Liberar la CPU inmediatamente cuando el proceso se bloquea
    pthread_mutex_lock(&mutex_lista_cpus);
    pthread_mutex_lock(&mutex_asignaciones);

    for (int i = 0; i < list_size(asignaciones_cpu); i++) {
        asignacion_cpu_proceso* asignacion = list_get(asignaciones_cpu, i);
        if (asignacion->pid == p->pid) {
            for (int j = 0; j < list_size(lista_cpus); j++) {
                cpu_conexion* cpu = list_get(lista_cpus, j);
                if (cpu->id_cpu == asignacion->id_cpu) {
                    cpu->ocupada = false;
                    log_info(logger_kernel, "[DEBUG] CPU %d liberada (PID %d se bloquea por IO)", cpu->id_cpu, p->pid);
                    
                    // Notificar al planificador que hay una CPU disponible
                    pthread_mutex_lock(&mutex_cola_ready);
                    if (!list_is_empty(cola_ready)) {
                        sem_post(&sem_procesos_en_ready);
                        log_info(logger_kernel, "[DEBUG] CPU liberada por IO - notificando planificador");
                    }
                    pthread_mutex_unlock(&mutex_cola_ready);
                    
                    break;
                }
            }
            break;
        }
    }

    pthread_mutex_unlock(&mutex_asignaciones);
    pthread_mutex_unlock(&mutex_lista_cpus);

    // Mover el proceso a BLOCKED
    pthread_mutex_lock(&mutex_cola_blocked);
    list_add(cola_blocked, p);
    cambiar_estado(p, BLOCKED);
    pthread_mutex_unlock(&mutex_cola_blocked);
    sem_post(&sem_procesos_en_blocked);
    log_info(logger_kernel, "## (%d) - Solicitando usar IO %s por %dms", p->pid, disp->nombre, tiempo);

    if (!disp->ocupado) {
        disp->ocupado = true;
        p->tiempo_io = tiempo;

        log_info(logger_kernel, "## (%d) - Dispositivo '%s' está libre. Enviando a IO %dms", p->pid, disp->nombre, tiempo);

        // Enviarle cod_op, pid y sleepingtime
        t_operaciones_kernel_io cod_op = IO_SOLICITUD;
        int socket_io = disp->socket;
        if (socket_io < 0) {
            log_error(logger_kernel, "No se encontró socket para dispositivo %s", disp->nombre);
            return;
        }
        
        log_info(logger_kernel, "[DEBUG IO] Enviando solicitud a dispositivo %s: PID=%d, tiempo=%dms", disp->nombre, p->pid, tiempo);
        send(socket_io, &cod_op, sizeof(int), 0);
        send(socket_io, &p->pid, sizeof(int), 0);
        send(socket_io, &p->tiempo_io, sizeof(int), 0);
        log_info(logger_kernel, "[DEBUG IO] Solicitud enviada correctamente");

        //creo hilo detach que espere la respuesta de fin de io (pid) o desconexion y ademas replanifique
        t_args_io* args_hilo = malloc(sizeof(t_args_io));
        args_hilo->socket_io = socket_io;
        args_hilo->pid = p->pid;
        args_hilo->dispositivo = disp;

        pthread_t hilo_respuesta;
        int err = pthread_create(&hilo_respuesta, NULL, hilo_esperar_respuesta_io, args_hilo);
        if (err != 0) {
            log_error(logger_kernel, "Error al crear hilo de respuesta IO: %s", strerror(err));
            free(args_hilo);
            return;
        }
        pthread_detach(hilo_respuesta);
        
    } else {
        // El dispositivo está ocupado, encolamos el proceso
        // Remover el proceso de BLOCKED temporalmente mientras espera en la cola del dispositivo
        pthread_mutex_lock(&mutex_cola_blocked);
        buscar_y_remover_de_lista_por_pid(cola_blocked, p->pid);
        pthread_mutex_unlock(&mutex_cola_blocked);
        
        p->tiempo_io = tiempo;
        list_add(disp->cola_espera, p);
        log_info(logger_kernel, "## (%d) - Dispositivo '%s' ocupado. Proceso encolado esperando (removido temporalmente de BLOCKED)", p->pid, disp->nombre);
    }
}


void* hilo_esperar_respuesta_io(void* args) {
    t_args_io* datos = (t_args_io*) args;
    int socket_io = datos->socket_io;
    int pid_esperado = datos->pid;
    t_dispositivo_io* disp = datos->dispositivo;
    free(datos);

    log_info(logger_kernel, "[DEBUG IO] Hilo creado para esperar respuesta de dispositivo %s para PID %d", disp->nombre, pid_esperado);
    
    // Configurar timeout de 30 segundos para evitar bloqueos indefinidos
    struct timeval timeout;
    timeout.tv_sec = 30;
    timeout.tv_usec = 0;
    setsockopt(socket_io, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    
    int pid_recibido;
    ssize_t res = recv(socket_io, &pid_recibido, sizeof(int), 0); //espera el pid del proceso que termino de hacer i/o
    
    log_info(logger_kernel, "[DEBUG IO] Respuesta recibida de dispositivo %s: PID=%d (esperado=%d), res=%zd", disp->nombre, pid_recibido, pid_esperado, res);
    
    if (res <= 0) {
        if (res == 0) {
            log_error(logger_kernel, "Dispositivo IO '%s' se desconectó durante operación de PID %d", disp->nombre, pid_esperado);
        } else {
            log_error(logger_kernel, "Timeout o error en dispositivo IO '%s' para PID %d", disp->nombre, pid_esperado);
        }
        // Desconexión del dispositivo detectada
        log_warning(logger_kernel, "Se desconectó el dispositivo IO '%s' (socket %d)", disp->nombre, socket_io);

        // el proceso pasa a EXIT
        pthread_mutex_lock(&mutex_cola_blocked);
        pcb* p = buscar_y_remover_de_lista_por_pid(cola_blocked, pid_esperado);
        pthread_mutex_unlock(&mutex_cola_blocked);
        
        if (p != NULL){
            pthread_mutex_lock(&mutex_cola_exit);
            cambiar_estado(p, EXIT);
            list_add(cola_exit, p);
            pthread_mutex_unlock(&mutex_cola_exit);

            imprimir_metricas(p);
            notificar_finalizacion_a_memoria(p->pid);
        }
        if (!list_is_empty(disp->cola_espera)) {
            // Busco si hay otro dispositivo (distinto socket) para trasnferirle los procesos en espera, si no hay, vaciar la cola de espera para el dispositivo IO desconectado
            t_dispositivo_io* otro = buscar_otro_dispositivo_io_activo(disp->nombre, disp->socket);
            if(otro == NULL){
                log_info(logger_kernel, "No hay otro dispositivo IO activo con nombre %s", disp->nombre);
                pthread_mutex_lock(&mutex_lista_dispositivos_io);
                while (!list_is_empty(disp->cola_espera)) {
                    pthread_mutex_lock(&mutex_cola_exit);
                    pcb* proceso = list_remove(disp->cola_espera, 0);
                    cambiar_estado(proceso, EXIT);
                    list_add(cola_exit, proceso);
                    pthread_mutex_unlock(&mutex_cola_exit);
                    imprimir_metricas(proceso);
                    notificar_finalizacion_a_memoria(proceso->pid);
                }
                eliminar_dispositivo_io(disp);
                pthread_mutex_unlock(&mutex_lista_dispositivos_io);
                return NULL;
            } else {
                log_info(logger_kernel, "Se encontró otra instancia activa del dispositivo %s en socket %d", otro->nombre, otro->socket);
                transferir_cola_espera(disp, otro);
                logear_cola_espera(otro, logger_kernel);
                eliminar_dispositivo_io(disp);
                activar_dispositivo_io(otro);
            }
        }

    } else {
        log_info(logger_kernel,"Hubo FIN de IO del PID %d", pid_recibido);
        replanificar_por_fin_de_io(pid_recibido);
        
        disp->ocupado = false;  // el dispositivo esta libre

        // chequear cola de espera, si hay procesos esperando desencola el primero y se envia a io, espera una respuesta
        if (!list_is_empty(disp->cola_espera)) {
            log_info(logger_kernel, "HABIA PROCESOS EN ESPERA POR IO.");
            pcb* siguiente = list_remove(disp->cola_espera, 0);
            log_info(logger_kernel, "Desencolando proceso %d para usar el dispositivo %s", siguiente->pid, disp->nombre);
            disp->ocupado = true; //dispositivo ocupado

            // Enviar a IO 
            enviar_a_io(disp, siguiente);

            // Crear nuevo hilo detach que espere la respuesta de fin de io
            t_args_io* nuevos_datos = malloc(sizeof(t_args_io));
            nuevos_datos->socket_io = disp->socket;
            nuevos_datos->pid = siguiente->pid;
            nuevos_datos->dispositivo = disp;

            pthread_t hilo;
            int err = pthread_create(&hilo, NULL, hilo_esperar_respuesta_io, nuevos_datos);
            if (err != 0) {
                log_error(logger_kernel, "Error al crear hilo de respuesta IO: %s", strerror(err));
                free(args);
                return NULL;
            }
            pthread_detach(hilo); 
            return NULL;
            
        } else {
            log_info(logger_kernel, "NO HABIA PROCESOS EN ESPERA POR IO.");
            return NULL;    
        }
    }
    return NULL;
}
void activar_dispositivo_io(t_dispositivo_io* disp) {
    pthread_mutex_lock(&mutex_lista_dispositivos_io);

    if (!disp->ocupado && !list_is_empty(disp->cola_espera)) {
        pcb* siguiente = list_remove(disp->cola_espera, 0);

        log_info(logger_kernel, "Activando dispositivo IO %s con PID %d", disp->nombre, siguiente->pid);

        enviar_a_io(disp, siguiente);

        // Crear hilo para esperar respuesta del IO
        t_args_io* datos = malloc(sizeof(t_args_io));
        datos->socket_io = disp->socket;
        datos->pid = siguiente->pid;
        datos->dispositivo = disp;

        pthread_t hilo;
        int err = pthread_create(&hilo, NULL, hilo_esperar_respuesta_io, datos);
        if (err != 0) {
            log_error(logger_kernel, "Error al crear hilo de respuesta IO: %s", strerror(err));
            free(datos);
        } else {
            pthread_detach(hilo);
            disp->ocupado = true;
        }
    }

    pthread_mutex_unlock(&mutex_lista_dispositivos_io);
}

void logear_cola_espera(t_dispositivo_io* disp, t_log* logger) {
    pthread_mutex_lock(&mutex_lista_dispositivos_io);

    int cantidad = list_size(disp->cola_espera);
    log_info(logger, "Cola de espera del dispositivo '%s' (socket %d): %d procesos", 
             disp->nombre, disp->socket, cantidad);

    for (int i = 0; i < cantidad; i++) {
        pcb* proceso = list_get(disp->cola_espera, i);
        log_info(logger, "-> Proceso PID: %d", proceso->pid);
    }

    pthread_mutex_unlock(&mutex_lista_dispositivos_io);
}

void transferir_cola_espera(t_dispositivo_io* origen, t_dispositivo_io* destino) {
    pthread_mutex_lock(&mutex_lista_dispositivos_io);

    while (!list_is_empty(origen->cola_espera)) {
        pcb* proceso = list_remove(origen->cola_espera, 0);
        list_add(destino->cola_espera, proceso);
    }

    pthread_mutex_unlock(&mutex_lista_dispositivos_io);
}

// para eliminar un dispositivo dinamicamente de la lista de disp cuando deje de usarse
void eliminar_dispositivo_io(t_dispositivo_io* disp) { 
    pthread_mutex_lock(&mutex_lista_dispositivos_io);
    list_remove_element(dispositivos_io, disp); // lo remueve de la lista de dispositivos
    pthread_mutex_unlock(&mutex_lista_dispositivos_io);

    list_destroy(disp->cola_espera);  // Solo libera la lista, no los pcbs
    free(disp);                       // Libera el struct
}

// para liberar al dispositivo una vez finalizado el kernel
void liberar_dispositivo_io(void* disp_void) {
    t_dispositivo_io* disp = (t_dispositivo_io*) disp_void;
    list_destroy(disp->cola_espera);
    free(disp);
}

bool enviar_a_io(t_dispositivo_io* disp, pcb* proceso) {
    if (!proceso) {
        log_warning(logger_kernel, "Intento de enviar proceso NULL a dispositivo %s", disp->nombre);
        return false;
    }

    int socket_io = disp->socket;
    t_operaciones_kernel_io cod_op = IO_SOLICITUD;

    if (socket_io < 0) {
        log_error(logger_kernel, "No se encontró socket para dispositivo %s", disp->nombre);
        return false;
    }

    if (send(socket_io, &cod_op, sizeof(int), 0) <= 0 ||
        send(socket_io, &proceso->pid, sizeof(int), 0) <= 0 ||
        send(socket_io, &proceso->tiempo_io, sizeof(int), 0) <= 0) {
        
        log_error(logger_kernel, "Fallo al enviar datos del proceso PID %d al dispositivo %s", proceso->pid, disp->nombre);
        return false;
    }

    log_info(logger_kernel, "Proceso PID %d enviado a dispositivo %s por %d ms", proceso->pid, disp->nombre, proceso->tiempo_io);
    return true;
}


void replanificar_por_fin_de_io(int pid_recibido) {
    pcb* proceso = NULL; // trabajamos con una copia del proceso

    // Intentar mover de BLOCKED a READY
    pthread_mutex_lock(&mutex_cola_blocked);
    proceso = buscar_y_remover_de_lista_por_pid(cola_blocked, pid_recibido);
    pthread_mutex_unlock(&mutex_cola_blocked);

    if (proceso != NULL) {
        pthread_mutex_lock(&mutex_cola_ready);
        cambiar_estado(proceso, READY);
        list_add(cola_ready, proceso);
        pthread_mutex_unlock(&mutex_cola_ready);
        sem_post(&sem_procesos_en_ready);
        
        // NO liberar CPU aquí - la CPU se liberó cuando el proceso fue a I/O
        // NO enviar interrupción - el proceso que terminó I/O simplemente va a READY
        
        log_info(logger_kernel, "## (%d) - Terminó operación de I/O - Pasa a READY", pid_recibido);
    } else {
        // Intentar mover de SUSPENDED_BLOCKED a SUSPENDED_READY
        pthread_mutex_lock(&mutex_cola_suspended_blocked);
        proceso = buscar_y_remover_de_lista_por_pid(cola_suspended_blocked, pid_recibido);
        pthread_mutex_unlock(&mutex_cola_suspended_blocked);

        if (proceso != NULL) {
            pthread_mutex_lock(&mutex_cola_suspended_ready);
            cambiar_estado(proceso, SUSPENDED_READY);
            list_add(cola_suspended_ready, proceso);
            pthread_mutex_unlock(&mutex_cola_suspended_ready);
            sem_post(&sem_procesos_en_new_o_suspended_ready);
        } else {
            log_error(logger_kernel, "## (%d) - No se encontró el proceso en BLOCKED ni SUSPENDED_BLOCKED", pid_recibido);
        }
    }
}

bool existe_io(char* nombre) {
    return buscar_dispositivo_io(nombre) != NULL;
}

// FUNCIONES DE CREACIÓN Y FINALIZACIÓN DE PROCESOS

// Crea un nuevo proceso y lo agrega a la cola NEW
void crear_nuevo_proceso(char* archivo, int tamanio) {
    int pid;

    // Generar PID único con protección de concurrencia
    pthread_mutex_lock(&mutex_pid);
    pid = contador_pid++;
    pthread_mutex_unlock(&mutex_pid);

    log_info(logger_kernel, "[DEBUG CREAR PROCESO] Intentando crear proceso PID=%d con archivo='%s' y tamaño=%d", pid, archivo, tamanio);

    //enviar_proceso_a_memoria(pid, tamanio, archivo);
    if (!enviar_proceso_a_memoria(pid, tamanio, archivo)) {
        log_error(logger_kernel, "Fallo al enviar proceso a Memoria, no se crea el PCB.");
        return;
    }

    log_info(logger_kernel, "[DEBUG CREAR PROCESO] Memoria aceptó el proceso PID=%d, creando PCB", pid);

    pcb* nuevo = crear_pcb(pid);
    nuevo->memoria_requerida = tamanio;

    pthread_mutex_lock(&mutex_cola_new);
    list_add(cola_new, nuevo);
    int tamanio_cola_new = list_size(cola_new);
    pthread_mutex_unlock(&mutex_cola_new);

    sem_post(&sem_procesos_en_new_o_suspended_ready);
    
    log_info(logger_kernel, "## (%d) - INIT_PROC: Nuevo proceso con archivo '%s' y tamaño %d", nuevo->pid, archivo, tamanio);
    log_info(logger_kernel, "[DEBUG CREAR PROCESO] Proceso PID=%d agregado a cola NEW (tamaño actual: %d). Semáforo NEW notificado.", pid, tamanio_cola_new);
    
    // Debug: mostrar estado después de crear proceso
    debug_mostrar_estado_colas();
}

// Envía la solicitud de creación de proceso a Memoria
bool enviar_proceso_a_memoria(int pid, int tamanio, char* path_archivo) {
    int conexion = crear_conexion(config_kernel_global.IP_MEMORIA, config_kernel_global.PUERTO_MEMORIA, logger_kernel, "memoria");
    log_info(logger_kernel, "Enviando handshake a memoria..");
    enviarHandshake(3, 1, conexion);

    log_info(logger_kernel, "Conectado exitosamente a Memoria por socket %d", conexion);
    if (conexion < 0) {
        log_error(logger_kernel, "No se pudo conectar a Memoria para crear proceso.");
        return false;
    }

    int cod_op = CREACION_PROCESO;
    int largo_nombre = strlen(path_archivo) + 1;

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = cod_op;
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, &largo_nombre, sizeof(int));
    agregar_a_paquete(paquete, path_archivo, largo_nombre);

    enviar_paquete(paquete, conexion, logger_kernel);
    eliminar_paquete(paquete);

    int respuesta = -9999;
    log_info(logger_kernel, "Esperando respuesta de memoria..");
    int recibidos = recv(conexion, &respuesta, sizeof(int), 0);
    log_info(logger_kernel, "Recibi %d bytes y la respuesta fue %d.", recibidos, respuesta);

    close(conexion);

    if (respuesta != 1) {
        log_error(logger_kernel, "Memoria rechazó la creación del proceso PID=%d", pid);
        return false;
    }

    return true;
}

// Notifica a Memoria la finalización de un proceso
void notificar_finalizacion_a_memoria(int pid) {
    int conexion = crear_conexion(config_kernel_global.IP_MEMORIA, config_kernel_global.PUERTO_MEMORIA, logger_kernel, "memoria");
    if (conexion == -1) {
        log_error(logger_kernel, "Error al conectar con Memoria para finalizar proceso PID: %d", pid);
        return;
    }

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = FINALIZACION_PROCESO;
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviarHandshake(3, 1, conexion);
    enviar_paquete(paquete, conexion, logger_kernel);
    eliminar_paquete(paquete);

    int confirmacion;
    recv(conexion, &confirmacion, sizeof(int), MSG_WAITALL);
    if (confirmacion != 1) {
        log_error(logger_kernel, "Error: Memoria no pudo finalizar el proceso PID: %d", pid);
    } else {
        log_info(logger_kernel, "Proceso PID %d finalizado correctamente en Memoria", pid);
    }

    close(conexion);
}

// Solicita un memory dump a Memoria
bool solicitar_memory_dump(int pid, int tamanio) {
    int conexion = crear_conexion(config_kernel_global.IP_MEMORIA, config_kernel_global.PUERTO_MEMORIA, logger_kernel, "memoria");
    if (conexion == -1) {
        log_error(logger_kernel, "Error al conectar con Memoria para memory dump de PID: %d", pid);
        return false;
    }

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = MEMORY_DUMP; 
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    enviarHandshake(3, 1, conexion);

    enviar_paquete(paquete, conexion, logger_kernel);
    eliminar_paquete(paquete);

    int confirmacion;
    recv(conexion, &confirmacion, sizeof(int), MSG_WAITALL);
    close(conexion);
    if (confirmacion != 1) {
        log_error(logger_kernel, "Error: Memoria falló en memory dump del proceso PID: %d", pid);
        return false;
    } else {
        log_info(logger_kernel, "Memory dump realizado para PID: %d", pid);
        return true;
    }

    
}


// Solicita a Memoria la desuspensión de un proceso
void desuspender_proceso_en_memoria(int pid, int tamanio) {
    int conexion = crear_conexion(config_kernel_global.IP_MEMORIA, config_kernel_global.PUERTO_MEMORIA, logger_kernel, "memoria");
    if (conexion == -1) {
        log_error(logger_kernel, "Error al conectar con Memoria para desuspender proceso PID: %d", pid);
        return;
    }

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = DES_SUSPENCION_PROCESO;
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    enviarHandshake(3, 1, conexion);
    enviar_paquete(paquete, conexion, logger_kernel);
    eliminar_paquete(paquete);

    int confirmacion;
    recv(conexion, &confirmacion, sizeof(int), MSG_WAITALL);
    if (confirmacion != 1) {
        log_error(logger_kernel, "Error: Memoria no pudo desuspender el proceso PID: %d", pid);
    } else {
        log_info(logger_kernel, "Proceso PID %d desuspendido correctamente", pid);
    }

    close(conexion);
}

// Solicita a Memoria la suspensión de un proceso
void suspender_proceso_en_memoria(int pid) {
    int conexion = crear_conexion(config_kernel_global.IP_MEMORIA, config_kernel_global.PUERTO_MEMORIA, logger_kernel, "memoria");
    if (conexion == -1) {
        log_error(logger_kernel, "Error al conectar con Memoria para suspender proceso PID: %d", pid);
        return;
    }

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = SUSPENCION_PROCESO;
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviarHandshake(3, 1, conexion);
    enviar_paquete(paquete, conexion, logger_kernel);
    eliminar_paquete(paquete);

    // Espera confirmación de Memoria
    int confirmacion;
    recv(conexion, &confirmacion, sizeof(int), MSG_WAITALL);
    if (confirmacion != 1) {
        log_error(logger_kernel, "Error: Memoria no pudo suspender el proceso PID: %d", pid);
    } else {
        log_info(logger_kernel, "Proceso PID %d suspendido correctamente", pid);
    }

    close(conexion);
}

// DESALOJO SRT Y ASIGNACIÓN DE CPU

// Verifica si debe desalojar el proceso en ejecución por SRT
void verificar_desalojo_srt(pcb* recien_llegado) {
    if (strcmp(config_kernel_global.ALGORITMO_CORTO_PLAZO, "SRT") != 0)
        return;

    pthread_mutex_lock(&mutex_cola_exec);
    if (list_is_empty(cola_exec)) {
        pthread_mutex_unlock(&mutex_cola_exec);
        return;
    }

    pcb* ejecutando = list_get(cola_exec, 0);
    double rafaga_actual = estimar_rafaga(ejecutando);
    double rafaga_nueva = estimar_rafaga(recien_llegado);
    pthread_mutex_unlock(&mutex_cola_exec);

    if (rafaga_nueva < rafaga_actual) {
        log_info(logger_kernel, "## (%d) Desalojará a PID=%d por menor ráfaga estimada (%.2f < %.2f)",
                recien_llegado->pid, ejecutando->pid, rafaga_nueva, rafaga_actual);

        // Buscar id_cpu asociado al pid ejecutando
        int id_cpu = -1;
        pthread_mutex_lock(&mutex_asignaciones);
        for (int i = 0; i < list_size(asignaciones_cpu); i++) {
            asignacion_cpu_proceso* asignacion = list_get(asignaciones_cpu, i);
            if (asignacion->pid == ejecutando->pid) {
                id_cpu = asignacion->id_cpu;
                break;
            }
        }
        pthread_mutex_unlock(&mutex_asignaciones);

        if (id_cpu == -1) {
            log_error(logger_kernel, "No se encontró una CPU asignada al PID=%d", ejecutando->pid);
            return;
        }

        // Buscar socket_interrupt de esa CPU
        int socket_interrupt = -1;
        pthread_mutex_lock(&mutex_lista_cpus);
        for (int i = 0; i < list_size(lista_cpus); i++) {
            cpu_conexion* cpu = list_get(lista_cpus, i);
            if (cpu->id_cpu == id_cpu) {
                socket_interrupt = cpu->socket_interrupt;
                break;
            }
        }
        pthread_mutex_unlock(&mutex_lista_cpus);

        if (socket_interrupt == -1) {
            log_error(logger_kernel, "No se encontró el socket_interrupt de la CPU %d", id_cpu);
            return;
        }

        int op = INTERRUPCION;
        send(socket_interrupt, &op, sizeof(int), 0);
        send(socket_interrupt, &ejecutando->pid, sizeof(int), 0);
    }
}

// Registra una nueva CPU en la lista de CPUs
void registrar_cpu_dispatch(int socket_dispatch, int id_cpu) {
    cpu_conexion* cpu = malloc(sizeof(cpu_conexion));
    cpu->id_cpu = id_cpu;
    cpu->socket_dispatch = socket_dispatch;
    cpu->socket_interrupt = -1;
    cpu->ocupada = false;

    pthread_mutex_lock(&mutex_lista_cpus);
    list_add(lista_cpus, cpu);

    // Intentar asociar sockets INTERRUPT pendientes
    for (int i = 0; i < list_size(sockets_interrupt_pendientes); i++) {
        interrupt_pendiente* pendiente = list_get(sockets_interrupt_pendientes, i);
        if (pendiente->id_cpu == id_cpu) {
            cpu->socket_interrupt = pendiente->socket_interrupt;
            log_info(logger_kernel, "Socket INTERRUPT %d asignado a CPU %d (asociación diferida)", pendiente->socket_interrupt, id_cpu);
            list_remove(sockets_interrupt_pendientes, i);
            free(pendiente);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_cpus);
}

// Obtiene un socket de dispatch de una CPU libre
int obtener_socket_dispatch_para_enviar() {
    pthread_mutex_lock(&mutex_lista_cpus);

    int socket = -1;

    for (int i = 0; i < list_size(lista_cpus); i++) {
        cpu_conexion* cpu = list_get(lista_cpus, i);
        if (!cpu->ocupada) {
            cpu->ocupada = true;  // marco a la cpu como ocupada
            socket = cpu->socket_dispatch;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_cpus);
    return socket;
}

// Envía una interrupción a una CPU específica
void enviar_interrupcion_a_cpu(int id_cpu, int pid) {
    pthread_mutex_lock(&mutex_lista_cpus);

    cpu_conexion* cpu = NULL;
    for (int i = 0; i < list_size(lista_cpus); i++) {
        cpu_conexion* temp = list_get(lista_cpus, i);
        if (temp->id_cpu == id_cpu) {
            cpu = temp;
            break;
        }
    }

    if (!cpu || cpu->socket_interrupt == -1) {
        log_error(logger_kernel, "No se encontró CPU %d con canal INTERRUPT disponible", id_cpu);
        pthread_mutex_unlock(&mutex_lista_cpus);
        return;
    }

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = INTERRUPCION;
    agregar_a_paquete(paquete, &pid, sizeof(int));

    enviar_paquete(paquete, cpu->socket_interrupt, logger_kernel);
    eliminar_paquete(paquete);

    log_info(logger_kernel, "Interrupción enviada a CPU %d para PID %d", id_cpu, pid);

    pthread_mutex_unlock(&mutex_lista_cpus);
}

// Envía una interrupción a la CPU que ejecuta un PID específico
void enviar_interrupcion_a_pid(int pid) {
    int id_cpu = -1;

    // Buscar el id_cpu que está ejecutando ese PID
    pthread_mutex_lock(&mutex_asignaciones);
    for (int i = 0; i < list_size(asignaciones_cpu); i++) {
        asignacion_cpu_proceso* asignacion = list_get(asignaciones_cpu, i);
        if (asignacion->pid == pid) {
            id_cpu = asignacion->id_cpu;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_asignaciones);

    if (id_cpu == -1) {
        log_error(logger_kernel, "No se encontró ninguna CPU ejecutando el PID %d", pid);
        return;
    }

    // Buscar el socket de INTERRUPT de esa CPU
    pthread_mutex_lock(&mutex_lista_cpus);
    cpu_conexion* cpu = NULL;
    for (int i = 0; i < list_size(lista_cpus); i++) {
        cpu_conexion* temp = list_get(lista_cpus, i);
        if (temp->id_cpu == id_cpu) {
            cpu = temp;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_cpus);

    if (!cpu || cpu->socket_interrupt == -1) {
        log_error(logger_kernel, "CPU %d no tiene canal INTERRUPT disponible", id_cpu);
        return;
    }

    // Enviar la interrupción
    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = INTERRUPCION;
    agregar_a_paquete(paquete, &pid, sizeof(int));

    enviar_paquete(paquete, cpu->socket_interrupt, logger_kernel);
    eliminar_paquete(paquete);

    log_info(logger_kernel, "Interrupción enviada a CPU %d (PID=%d)", id_cpu, pid);

    // Proteger el acceso a ocupada con mutex
    pthread_mutex_lock(&mutex_lista_cpus);
    cpu->ocupada = false;
    log_info(logger_kernel, "[DEBUG] CPU %d liberada por interrupción (PID=%d)", id_cpu, pid);
    
    // Notificar al planificador que hay una CPU disponible
    pthread_mutex_lock(&mutex_cola_ready);
    if (!list_is_empty(cola_ready)) {
        sem_post(&sem_procesos_en_ready);
        log_info(logger_kernel, "[DEBUG] CPU liberada por interrupción - notificando planificador");
    }
    pthread_mutex_unlock(&mutex_cola_ready);
    
    pthread_mutex_unlock(&mutex_lista_cpus);
}

// Función de debug para mostrar el estado de todas las colas
void debug_mostrar_estado_colas() {
    log_info(logger_kernel, "=== ESTADO DE COLAS ===");
    
    pthread_mutex_lock(&mutex_cola_new);
    log_info(logger_kernel, "Cola NEW: %d procesos", list_size(cola_new));
    pthread_mutex_unlock(&mutex_cola_new);
    
    pthread_mutex_lock(&mutex_cola_ready);
    log_info(logger_kernel, "Cola READY: %d procesos", list_size(cola_ready));
    for (int i = 0; i < list_size(cola_ready); i++) {
        pcb* p = list_get(cola_ready, i);
        log_info(logger_kernel, "  - PID %d", p->pid);
    }
    pthread_mutex_unlock(&mutex_cola_ready);
    
    pthread_mutex_lock(&mutex_cola_exec);
    log_info(logger_kernel, "Cola EXEC: %d procesos", list_size(cola_exec));
    for (int i = 0; i < list_size(cola_exec); i++) {
        pcb* p = list_get(cola_exec, i);
        log_info(logger_kernel, "  - PID %d", p->pid);
    }
    pthread_mutex_unlock(&mutex_cola_exec);
    
    pthread_mutex_lock(&mutex_cola_blocked);
    log_info(logger_kernel, "Cola BLOCKED: %d procesos", list_size(cola_blocked));
    for (int i = 0; i < list_size(cola_blocked); i++) {
        pcb* p = list_get(cola_blocked, i);
        log_info(logger_kernel, "  - PID %d (esperando IO)", p->pid);
    }
    pthread_mutex_unlock(&mutex_cola_blocked);
    
    pthread_mutex_lock(&mutex_cola_exit);
    log_info(logger_kernel, "Cola EXIT: %d procesos", list_size(cola_exit));
    for (int i = 0; i < list_size(cola_exit); i++) {
        pcb* p = list_get(cola_exit, i);
        log_info(logger_kernel, "  - PID %d", p->pid);
    }
    pthread_mutex_unlock(&mutex_cola_exit);
    
    log_info(logger_kernel, "=======================");
}

// FUNCIÓN DE LIMPIEZA GENERAL

// Libera toda la memoria al finalizar el programa (para evitar memory leaks)
void limpiar_memoria_kernel() {
    log_info(logger_kernel, "Iniciando limpieza de memoria del kernel...");
    
    // Liberar las colas de planificación
    destruir_colas_planificacion();
    log_info(logger_kernel, "Colas de planificación liberadas");
    
    // Liberar mutex de las colas
    destruir_colas_mutex_planificacion();
    log_info(logger_kernel, "Mutex de colas liberados");
    
    // Liberar dispositivos IO y su mutex
    destruir_lista_y_mutex_dispositivos_io();
    log_info(logger_kernel, "Lista de dispositivos IO liberada");
    
    // Liberar lista de CPUs y asignaciones
    pthread_mutex_lock(&mutex_lista_cpus);
    list_destroy_and_destroy_elements(lista_cpus, free);
    pthread_mutex_unlock(&mutex_lista_cpus);
    pthread_mutex_destroy(&mutex_lista_cpus);
    log_info(logger_kernel, "Lista de CPUs liberada");
    
    pthread_mutex_lock(&mutex_asignaciones);
    list_destroy_and_destroy_elements(asignaciones_cpu, free);
    pthread_mutex_unlock(&mutex_asignaciones);
    pthread_mutex_destroy(&mutex_asignaciones);
    log_info(logger_kernel, "Lista de asignaciones CPU liberada");
    
    // Liberar lista de sockets interrupt pendientes
    if (sockets_interrupt_pendientes) {
        list_destroy_and_destroy_elements(sockets_interrupt_pendientes, free);
    }
    log_info(logger_kernel, "Sockets interrupt pendientes liberados");
    
    // Liberar semáforos
    destruir_semaforos();
    sem_destroy(&sem_procesos_en_ready);
    sem_destroy(&sem_procesos_en_blocked);
    pthread_mutex_destroy(&mutex_pid);
    log_info(logger_kernel, "Semáforos liberados");
    
    // Liberar memoria de la configuración global
    if (config_global_ptr) {
        config_destroy(config_global_ptr);
        log_info(logger_kernel, "Configuración global liberada");
    }
    
    // Liberar el logger al final
    log_info(logger_kernel, "Limpieza de memoria completada");
    log_destroy(logger_kernel);
}