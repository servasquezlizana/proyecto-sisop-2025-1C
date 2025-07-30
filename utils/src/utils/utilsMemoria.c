#include "utilsMemoria.h"

pthread_mutex_t tabla_mxt;
pthread_mutex_t metricas_mtx;
pthread_mutex_t id_tabla_mxt;
pthread_mutex_t suspencion_mtx;
t_dictionary* tablas_por_proceso; 
t_dictionary* metricas_por_pid;
t_dictionary* marcos_por_pid;     // Diccionario PID → lista de marcos asignados
bool* marcos_libres; // Bitmap de marcos
int total_marcos;
t_swap_manager* swap;
t_list* paginas_en_swap;
pthread_mutex_t marcos_mtx;


//Realizo la lectura del config de memoria
config_memoria inicializarConfiguracionMemoria(){

    t_config* memoria_config = config_create("./memoria.config");
    config_memoria config_data_memoria;
    


    //inicializo las variables de config
    config_data_memoria.PUERTO_ESCUCHA = config_get_int_value(memoria_config, "PUERTO_ESCUCHA");
    config_data_memoria.TAM_MEMORIA = config_get_int_value(memoria_config, "TAM_MEMORIA");
    config_data_memoria.TAM_PAGINA = config_get_int_value(memoria_config, "TAM_PAGINA");
    config_data_memoria.ENTRADAS_POR_TABLA = config_get_int_value(memoria_config, "ENTRADAS_POR_TABLA");
    config_data_memoria.CANTIDAD_NIVELES = config_get_int_value(memoria_config, "CANTIDAD_NIVELES");
    config_data_memoria.RETARDO_MEMORIA = config_get_int_value(memoria_config, "RETARDO_MEMORIA");
    config_data_memoria.PATH_SWAPFILE = strdup(config_get_string_value(memoria_config, "PATH_SWAPFILE"));
    config_data_memoria.RETARDO_SWAP = config_get_int_value(memoria_config, "RETARDO_SWAP");
    config_data_memoria.LOG_LEVEL = strdup(config_get_string_value(memoria_config, "LOG_LEVEL"));
    config_data_memoria.DUMP_PATH = strdup(config_get_string_value(memoria_config, "DUMP_PATH"));
    config_data_memoria.PATH_INSTRUCCIONES = strdup(config_get_string_value(memoria_config, "PATH_INSTRUCCIONES"));
    
    config_destroy(memoria_config);
    
    return config_data_memoria;
};

//Inicializo las estructuras de Marcos totales, Marcos libres
// Los diccionarios y mutex de Pseudocodigo, Marcos por PID, Tablas por Proceso, Swap y Metricas por PID
void inicializar_estructuras_memoria() {
    total_marcos = (1024*1024) / config_data_memoria.TAM_PAGINA;
    marcos_libres = malloc(total_marcos * sizeof(bool));

    if (marcos_libres == NULL) {
        log_error(logger_memoria, "Fallo al reservar memoria para marcos_libres");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < total_marcos; i++)
        marcos_libres[i] = true;

    pseudocodigo = dictionary_create();
    marcos_por_pid = dictionary_create();
    tablas_por_proceso = dictionary_create();
    swap = inicializar_swap();
    metricas_por_pid = dictionary_create();

    pthread_mutex_init(&tabla_mxt, NULL);
    pthread_mutex_init(&metricas_mtx, NULL);
    pthread_mutex_init(&pseudocodigo_mtx, NULL);
    pthread_mutex_init(&marcos_mtx, NULL);
    pthread_mutex_init(&suspencion_mtx, NULL);
    

    memoria_principal = malloc(config_data_memoria.TAM_MEMORIA);
}

//Inicializo el servidor de memoria para que puedan conectarse Kernel y las CPUs
int iniciarServidorMemoria(int puerto)
{

    int socket_servidor;

    struct addrinfo hints, *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

getaddrinfo(NULL, string_itoa(puerto), &hints, &servinfo);

    // Creamos el socket de escucha del servidor

    socket_servidor = socket(   servinfo->ai_family,
                                servinfo->ai_socktype,
                                servinfo->ai_protocol);

    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEPORT,&(int){1}, sizeof(int));

    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

    listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(servinfo);

    return socket_servidor;
}


// Funcion que valida los handshakes recibidos de Kernel y CPU, para saber cual es el cliente que se conecta
bool handshake_recibidos(int respuestaEsperada, int respuestaAEnviar, int fd_conexion) {
    int recibido = 0;

    if (recv(fd_conexion, &recibido, sizeof(int), MSG_WAITALL) <= 0) {
        log_warning(logger_memoria, "Error recibiendo handshake (fd=%d)", fd_conexion);
        return false;
    }


    if (recibido == respuestaEsperada) {
    send(fd_conexion, &respuestaAEnviar, sizeof(int), 0);
    return true;
    }
    else 
    return false;


}

t_paquete_kernel* recibir_paquete_kernel(int cliente_kernel){
    t_paquete_kernel* paquete = malloc(sizeof(t_paquete_kernel));
    paquete->buffer = malloc(sizeof(t_buffer));
    
    log_info(logger_memoria, "Esperando recibir paquete de kernel..");

    if (recv(cliente_kernel, &(paquete->codigo_operacion), sizeof(int), MSG_WAITALL) <= 0) {
        log_warning(logger_memoria, "Error al recibir código de operación");
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    log_info(logger_memoria, "recibio COD OP: %d", paquete->codigo_operacion);

    if (recv(cliente_kernel, &(paquete->buffer->size), sizeof(int), MSG_WAITALL) <= 0) {
        log_warning(logger_memoria, "Error al recibir tamaño del buffer");
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    paquete->buffer->stream = malloc(paquete->buffer->size);
    if (recv(cliente_kernel, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL) <= 0) {
        log_warning(logger_memoria, "Error al recibir stream del buffer");
        free(paquete->buffer->stream);
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    return paquete;
}


t_paquete_CPU* recibir_paquete_cpu(int cliente_CPU){
    t_paquete_CPU* paquete = malloc(sizeof(t_paquete_kernel));
    paquete->buffer = malloc(sizeof(t_buffer));

    log_info(logger_memoria, "entro a la funcion recibir paquete CPU");

    if (recv(cliente_CPU, &(paquete->codigo_operacion), sizeof(int), MSG_WAITALL) <= 0) {
        log_warning(logger_memoria, "Error al recibir código de operación");
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    log_info(logger_memoria, "recibio COD OP: %d", paquete->codigo_operacion);

    if (recv(cliente_CPU, &(paquete->buffer->size), sizeof(int), MSG_WAITALL) <= 0) {
        log_warning(logger_memoria, "Error al recibir tamaño del buffer");
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    paquete->buffer->stream = malloc(paquete->buffer->size);
    if (recv(cliente_CPU, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL) <= 0) {
        log_warning(logger_memoria, "Error al recibir stream del buffer");
        free(paquete->buffer->stream);
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    return paquete;
}


t_swap_manager* inicializar_swap() {
    swap = malloc(sizeof(t_swap_manager));

    int cantidad_marcos = config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA;

    swap->tam_pagina = config_data_memoria.TAM_PAGINA;
    swap->cant_frames = cantidad_marcos;

    swap->archivo = fopen(config_data_memoria.PATH_SWAPFILE, "wb+");
    if (!swap->archivo) {
        log_error(logger_memoria, "No se pudo abrir o crear el archivo de swap: %s", config_data_memoria.PATH_SWAPFILE);
        exit(EXIT_FAILURE);
    }

    char *buffer_vacio = calloc(1, config_data_memoria.TAM_PAGINA);
    for (uint32_t i = 0; i < cantidad_marcos; i++)
        fwrite(buffer_vacio, config_data_memoria.TAM_PAGINA, 1, swap->archivo);
    free(buffer_vacio);
    fflush(swap->archivo);

    swap->bitmap_frames = calloc(cantidad_marcos, sizeof(bool));
    paginas_en_swap = list_create();

    pthread_mutex_init(&swap->mutex, NULL);
    log_info(logger_memoria, "SWAP inicializado en %s con %u frames de %u bytes",
             config_data_memoria.PATH_SWAPFILE, cantidad_marcos, config_data_memoria.TAM_PAGINA);
    return swap;
}

// Se le envia la configuracion iniciala a la CPU (TAM_PAGINA, ENTRADAS_POR_TABLA, CANTIDAD_NIVELES)
void enviar_configuracion_a_cpu(int cliente_CPU) {
    int tam_pagina = config_data_memoria.TAM_PAGINA;
    int entradas_por_tabla = config_data_memoria.ENTRADAS_POR_TABLA;
    int cantidad_niveles = config_data_memoria.CANTIDAD_NIVELES;

    // Armamos buffer
    t_paquete_CPU* paquete = malloc(sizeof(t_paquete_CPU));
    paquete->codigo_operacion = TAM_PAGS;
    paquete->buffer = malloc(sizeof(t_buffer));

    paquete->buffer->size = sizeof(int) * 3;
    paquete->buffer->stream = malloc(paquete->buffer->size);

    int offset = 0;
    memcpy(paquete->buffer->stream + offset, &tam_pagina, sizeof(int));
    offset += sizeof(int);
    memcpy(paquete->buffer->stream + offset, &entradas_por_tabla, sizeof(int));
    offset += sizeof(int);
    memcpy(paquete->buffer->stream + offset, &cantidad_niveles, sizeof(int));

    // Armar stream completo
    int total_size = sizeof(int) + sizeof(int) + paquete->buffer->size;
    void* stream_a_enviar = malloc(total_size);

    int desplazamiento = 0;
    memcpy(stream_a_enviar + desplazamiento, &paquete->codigo_operacion, sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(stream_a_enviar + desplazamiento, &paquete->buffer->size, sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(stream_a_enviar + desplazamiento, paquete->buffer->stream, paquete->buffer->size);

    send(cliente_CPU, stream_a_enviar, total_size, 0);

    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
    free(stream_a_enviar);

    log_info(logger_memoria, "Configuración enviada a CPU: TAM_PAGINA=%d, ENTRADAS_POR_TABLA=%d, CANTIDAD_NIVELES=%d",
             tam_pagina, entradas_por_tabla, cantidad_niveles);
}

//Se almacena el contnido del pseudocódigo indicado por Kernel en el diccionario para luego mandarselo a CPU
void almacenar_pseudocodigo(int pid, char* nombre_archivo) {
    t_list* lista_instrucciones = list_create();

    // Armo el path completo
    char* path = string_new();
    string_append(&path, config_data_memoria.PATH_INSTRUCCIONES);
    string_append(&path, nombre_archivo);

    FILE* archivo = fopen(path, "r");
    if (!archivo) {
        log_error(logger_memoria, "No se pudo abrir el archivo de pseudocódigo: %s", path);
        list_destroy(lista_instrucciones);
        free(path);
        return;
    }

    char* linea = NULL;
    size_t tam = 0;
    char* pid_char = string_itoa(pid);

    while (getline(&linea, &tam, archivo) != -1) {
        size_t len = strlen(linea);
        if (len > 0 && linea[len - 1] == '\n') {
            linea[len - 1] = '\0';
        }
        char* linea_dup = string_duplicate(linea);
        list_add(lista_instrucciones, linea_dup);
    }

    pthread_mutex_lock(&pseudocodigo_mtx);
    dictionary_put(pseudocodigo, pid_char, lista_instrucciones);
    pthread_mutex_unlock(&pseudocodigo_mtx);

    free(linea);    
    fclose(archivo);
    free(path);
    free(pid_char);
}


// *Deserializar mensaje de Kernel con pseudocódigo*
char* deserializar_crear_proceso(t_buffer* buffer, int* pid, int* tamanio) {
    int desplazamiento = 0;

    memcpy(pid, buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(tamanio, buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    int longitud = 0;
    memcpy(&longitud, buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    char* pseudo_codigo = malloc(longitud + 1);
    memcpy(pseudo_codigo, buffer->stream + desplazamiento, longitud);
    pseudo_codigo[longitud] = '\0';

    return pseudo_codigo;
}

// Se genera la creacion de un nuevo proceso solicitado por Kernel
void procesar_creacion_proceso(t_paquete_kernel* paquete, int cliente) {
    int pid, tamanio;
    char* codigo = deserializar_crear_proceso(paquete->buffer, &pid, &tamanio);
    almacenar_pseudocodigo(pid, codigo);
    free(codigo);
    inicializar_proceso(pid, tamanio, cliente);
}

// Responde a la solicitud de disponibilidad de memoria dependiendo del tamaño solicitado
void procesar_disponibilidad_memoria(t_paquete_kernel* paquete, int cliente){
    int pid, tamanio;
    int desplazamiento = 0;

    memcpy(&pid, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(&tamanio, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    disponibilidad_memoria(tamanio, pid, cliente);
}

// Crea una tabla de páginas multinivel del proceso nivel_actual hasta el final
// Devuelve un puntero a t_nivel_tabla que puede tener subtablas o páginas

t_nivel_tabla* crear_tabla_nivel(int nivel_actual, int* pagina_actual, int paginas_necesarias) {
    t_nivel_tabla* tabla = malloc(sizeof(t_nivel_tabla));
    tabla->es_hoja = (nivel_actual == config_data_memoria.CANTIDAD_NIVELES - 1);

    if (tabla->es_hoja) {
        tabla->contenido.entradas_pagina = list_create();
        for (int i = 0; i < config_data_memoria.ENTRADAS_POR_TABLA && *pagina_actual < paginas_necesarias; i++) {
            t_entrada_pagina* entrada = malloc(sizeof(t_entrada_pagina));
            entrada->numero_pagina = (*pagina_actual)++;
            entrada->marco = -1;
            entrada->modificado = false;
            entrada->usado = true;
            list_add(tabla->contenido.entradas_pagina, entrada);
        }
    } else {
        tabla->contenido.tablas_hijas = list_create();
        for (int i = 0; i < config_data_memoria.ENTRADAS_POR_TABLA && *pagina_actual < paginas_necesarias; i++) {
            t_nivel_tabla* hijo = crear_tabla_nivel(nivel_actual + 1, pagina_actual, paginas_necesarias);
            list_add(tabla->contenido.tablas_hijas, hijo);
        }
    }

    return tabla;
}


void deserializar_buffer(int cliente, t_paquete_CPU* paquete, int* pid, int* tid, int* pc){
    int desplazamiento = 0;
    memcpy(pid, paquete->buffer->stream + desplazamiento, sizeof(int)); // primero recibo pid
    desplazamiento += sizeof(int);
    memcpy(pc, paquete->buffer->stream + desplazamiento, sizeof(int)); // segundo recibo pc
}

//Le envia la instruccion al cliente CPU a medida que este la solicite, con el retardo adecuado
void enviar_instruccion(int cliente_CPU, t_paquete_CPU* paquete, t_log* logger_memoria){
    int pid, tid, pc;
    deserializar_buffer(cliente_CPU, paquete, &pid, &tid, &pc);

    // Obtener pseudocódigo por PID 
    char* pid_char = string_itoa(pid);

    pthread_mutex_lock(&pseudocodigo_mtx);
    t_list* instrucciones = (t_list*)dictionary_get(pseudocodigo, pid_char);
    pthread_mutex_unlock(&pseudocodigo_mtx);

    char* instruccion = list_get(instrucciones, pc);

    log_info(logger_memoria, "## PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, instruccion);

    // Incrementar metrica
    pthread_mutex_lock(&metricas_mtx);
    t_metricas_proceso* metricas = (t_metricas_proceso*)dictionary_get(metricas_por_pid, pid_char);
    if (metricas) {
        metricas->instrucciones_solicitadas++;
    }
    pthread_mutex_unlock(&metricas_mtx);

    // Enviar la instrucción
    enviar_paquete_instruccion(cliente_CPU, instruccion, P_INSTRUCCION, logger_memoria, config_data_memoria.RETARDO_MEMORIA);

    free(pid_char);
}

void enviar_paquete_instruccion(int cliente, char* contenido, t_operaciones_cpu codigo_operacion, t_log* logger, int retardo_time) {
    int largo = strlen(contenido);

    t_paquete_CPU* paquete = malloc(sizeof(t_paquete_CPU));
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->codigo_operacion = codigo_operacion;

    paquete->buffer->size = sizeof(int) + largo;
    paquete->buffer->stream = malloc(paquete->buffer->size);

    memcpy(paquete->buffer->stream, &largo, sizeof(int));
    memcpy(paquete->buffer->stream + sizeof(int), contenido, largo);

    int total = sizeof(int) + sizeof(int) + paquete->buffer->size;
    void* stream = malloc(total);

    int desp = 0;
    memcpy(stream + desp, &paquete->codigo_operacion, sizeof(int)); desp += sizeof(int);
    memcpy(stream + desp, &paquete->buffer->size, sizeof(int)); desp += sizeof(int);
    memcpy(stream + desp, paquete->buffer->stream, paquete->buffer->size);

    retardo(retardo_time);
    send(cliente, stream, total, 0);

    free(stream);
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
}


void retardo(int retardo_time){
    usleep(retardo_time * 1000);
}

// Liberar tabla de páginas y marcos asignados al proceso
void liberar_tabla_nivel(t_nivel_tabla* tabla) {
    if (!tabla) return;

    if (tabla->es_hoja) {
        for (int i = 0; i < list_size(tabla->contenido.entradas_pagina); i++) {
            t_entrada_pagina* entrada = list_get(tabla->contenido.entradas_pagina, i);
            if (entrada->marco != -1) {
                marcos_libres[entrada->marco] = true;
            }
            free(entrada);
        }
        list_destroy(tabla->contenido.entradas_pagina);
    } else {
        for (int i = 0; i < list_size(tabla->contenido.tablas_hijas); i++) {
            t_nivel_tabla* subtabla = list_get(tabla->contenido.tablas_hijas, i);
            liberar_tabla_nivel(subtabla);
        }
        list_destroy(tabla->contenido.tablas_hijas);
    }

    free(tabla);

}

//Libera todas las estructuras de paginación asociadas a un proceso
void eliminar_tabla_paginas(int pid) {

    char* pid_str = string_itoa(pid);

    // Buscar y quitar el proceso del diccionario
    pthread_mutex_lock(&tabla_mxt);
    t_nivel_tabla* proceso = dictionary_remove(tablas_por_proceso, pid_str);
    pthread_mutex_unlock(&tabla_mxt);
    free(pid_str);

    if (proceso == NULL) {
        log_error(logger_memoria, "No se encontró el proceso PID %d en memoria", pid);
        return;
    }

    // Liberar la tabla de páginas recursivamente
    liberar_tabla_nivel(proceso);

    // Metricas
    pthread_mutex_lock(&metricas_mtx);
    char* clave = string_itoa(pid);
    t_metricas_proceso* m = dictionary_get(metricas_por_pid, clave);
    m->accesos_tablas_paginas++;
    free(clave);
    pthread_mutex_unlock(&metricas_mtx);

    log_info(logger_memoria, "Estructura de paginación liberada para el proceso PID %d", pid);
}

// Asignar marcos a las paginas finales del proceso y ademas asocia en el diccionario marcos_por_pid
void asignar_marcos_a_tabla(t_nivel_tabla* tabla, int paginas_necesarias, int* paginas_asignadas, int pid) {
    char *pid_str = string_itoa(pid);

    if (tabla->es_hoja) {
        for (int i = 0; i < list_size(tabla->contenido.entradas_pagina) && *paginas_asignadas < paginas_necesarias; i++) {
            t_entrada_pagina* entrada = list_get(tabla->contenido.entradas_pagina, i);

            for (int m = 0; m < total_marcos; m++) {  
                if (marcos_libres[m]) { 
                    entrada->marco = m;
                    marcos_libres[m] = false; 
                    (*paginas_asignadas)++;

                    
                    // Registrar el marco en marcos_por_pid
                    pthread_mutex_lock(&marcos_mtx);
                    t_list *lista_marcos = dictionary_get(marcos_por_pid, pid_str);
                    pthread_mutex_unlock(&marcos_mtx);
                    if (!lista_marcos) {
                        lista_marcos = list_create();
                        pthread_mutex_lock(&marcos_mtx);
                        dictionary_put(marcos_por_pid, pid_str, lista_marcos);
                        pthread_mutex_unlock(&marcos_mtx);
                    }
                    int *marco_ptr = malloc(sizeof(int));
                    *marco_ptr = m;
                    list_add(lista_marcos, marco_ptr);
                    break;
                }
            }
        }
    } else {
        for (int i = 0; i < list_size(tabla->contenido.tablas_hijas) && *paginas_asignadas < paginas_necesarias; i++) {
            asignar_marcos_a_tabla(list_get(tabla->contenido.tablas_hijas, i), paginas_necesarias, paginas_asignadas, pid);
        }
    }

    free(pid_str);
}


void inicializar_metricas(int pid) {
    t_metricas_proceso* m = calloc(1, sizeof(t_metricas_proceso)); //Inicializo todo en 0
    char* clave = string_itoa(pid);
    pthread_mutex_lock(&metricas_mtx);
    dictionary_put(metricas_por_pid, clave, m);
    pthread_mutex_unlock(&metricas_mtx);
    free(clave);
}

// Inicializa el proceso con todas las estrucuras necesarias:
// - Tabla de páginas multinivel, marcos asignados, métricas
void inicializar_proceso(int pid, int tamanio, int cliente) {
    log_info(logger_memoria, "Inicializando proceso PID %d con tamaño %d bytes", pid, tamanio);

    disponibilidad_memoria(tamanio, pid, cliente);

    int paginas_necesarias = (tamanio + config_data_memoria.TAM_PAGINA - 1) / config_data_memoria.TAM_PAGINA;

    // Crear tabla de páginas para el proceso
    int pagina_actual = 0;
    t_nivel_tabla* raiz = crear_tabla_nivel(0, &pagina_actual, paginas_necesarias);

    // Guardar tabla en el diccionario
    char* clave = string_itoa(pid);
    pthread_mutex_lock(&tabla_mxt);
    dictionary_put(tablas_por_proceso, clave, raiz);
    pthread_mutex_unlock(&tabla_mxt);

    // Asignar marcos a la tabla
    int asignadas = 0;
    asignar_marcos_a_tabla(raiz, paginas_necesarias, &asignadas, pid);

    // Inicializar métricas
    inicializar_metricas(pid);

    // Responder al cliente
    int resp = 1;
    send(cliente, &resp, sizeof(int), 0);
    log_info(logger_memoria, "## PID: %d - Proceso Creado - Tamaño: %d", pid, tamanio);

    free(clave);
}


void disponibilidad_memoria(int tamanio, int pid, int cliente){
    
    int paginas_necesarias = (tamanio - 1) / config_data_memoria.TAM_PAGINA;

    int disponibles = config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA;


    if (disponibles < paginas_necesarias) {
        send(cliente, 0, sizeof(int), 0);
        log_warning(logger_memoria, "No hay marcos suficientes para PID %d (%d necesarios, %d libres)", pid, paginas_necesarias, disponibles);
        return;
    }
    else {    int respuesta = 1;
    send(cliente, &respuesta, sizeof(int), 0);}
}


void suspender_proceso(int pid, t_nivel_tabla *tabla) {
    if (!tabla) {
        log_error(logger_memoria, "No se encontró tabla de páginas para PID %d", pid);
        return;
    }

    if (tabla->es_hoja) {
        for (int i = 0; i < list_size(tabla->contenido.entradas_pagina); i++) {
            t_entrada_pagina *pagina = list_get(tabla->contenido.entradas_pagina, i);

            if (pagina->marco != -1) {
                void *direccion = memoria_principal + pagina->marco * config_data_memoria.TAM_PAGINA;

                log_info(logger_memoria, "Suspender PID %d - Página %d → Marco %d → SWAP", pid, pagina->numero_pagina, pagina->marco);

                bool exito = guardar_pagina_en_swap(pid, pagina->numero_pagina, direccion);

                if (exito) {
                    int marco_liberado = pagina->marco;

                    marcos_libres[marco_liberado] = true;
                    pagina->marco = -1;
                    pagina->usado = 0;

                    // Eliminar el marco de marcos_por_pid
                    char* pid_str = string_itoa(pid);
                    pthread_mutex_lock(&marcos_mtx);
                    t_list* lista_marcos = dictionary_get(marcos_por_pid, pid_str);
                    if (lista_marcos) {
                        for (int j = 0; j < list_size(lista_marcos); j++) {
                            int* m = list_get(lista_marcos, j);
                            if (*m == marco_liberado) {
                                list_remove_and_destroy_element(lista_marcos, j, free);
                                break;
                            }
                        }
                    }
                    pthread_mutex_unlock(&marcos_mtx);
                    free(pid_str);

                    log_info(logger_memoria, "PID %d - Página %d movida a SWAP y marco %d liberado", pid, pagina->numero_pagina, marco_liberado);
                } else {
                    log_error(logger_memoria, "PID %d - No se pudo mover página %d a SWAP. Se conserva en RAM.", pid, pagina->numero_pagina);
                }
            }
        }

    } else {
        for (int i = 0; i < list_size(tabla->contenido.tablas_hijas); i++) {
            t_nivel_tabla *subtabla = list_get(tabla->contenido.tablas_hijas, i);
            suspender_proceso(pid, subtabla);
        }
    }
}




bool guardar_pagina_en_swap(int pid, int nro_pagina, void *contenido) {
    pthread_mutex_lock(&swap->mutex);

    int disponibles = 0;
    for (int i = 0; i < swap->cant_frames; i++) {
        if (!swap->bitmap_frames[i]) disponibles++;
    }
    log_info(logger_memoria, "SWAP disponible: %d/%d frames libres antes de guardar PID %d página %d",
             disponibles, swap->cant_frames, pid, nro_pagina);

    for (int i = 0; i < swap->cant_frames; i++) {
        if (!swap->bitmap_frames[i]) {
            swap->bitmap_frames[i] = true;

            fseek(swap->archivo, i * swap->tam_pagina, SEEK_SET);
            usleep(config_data_memoria.RETARDO_SWAP*1000);
            fwrite(contenido, swap->tam_pagina, 1, swap->archivo);
            fflush(swap->archivo);

            // Actualizar si ya existía
            for (int j = 0; j < list_size(paginas_en_swap); j++) {
                t_pagina_swap *existente = list_get(paginas_en_swap, j);
                if (existente->pid == pid && existente->nro_pagina == nro_pagina) {
                    existente->frame_swap = i;
                    log_warning(logger_memoria, "SWAP: PID %d - Página %d ya estaba. Actualizado a frame %d", pid, nro_pagina, i);
                    pthread_mutex_unlock(&swap->mutex);
                    return true;
                }
            }

            // Agregar nueva
            t_pagina_swap *pagina = malloc(sizeof(t_pagina_swap));
            pagina->pid = pid;
            pagina->nro_pagina = nro_pagina;
            pagina->frame_swap = i;
            list_add(paginas_en_swap, pagina);

            log_info(logger_memoria, "SWAP: PID %d - Página %d guardada en frame %d", pid, nro_pagina, i);

            pthread_mutex_unlock(&swap->mutex);
            return true;
        }
    }

    log_error(logger_memoria, "SWAP: No hay espacio para guardar página %d del PID %d", nro_pagina, pid);
    pthread_mutex_unlock(&swap->mutex);
    return false;
}



void reanudar_proceso(int pid, t_nivel_tabla *tabla) {
    if (!tabla) {
        log_error(logger_memoria, "PID %d - No se encontró tabla para reanudar", pid);
        return;
    }

    if (tabla->es_hoja) {
        for (int i = 0; i < list_size(tabla->contenido.entradas_pagina); i++) {
            t_entrada_pagina *pagina = list_get(tabla->contenido.entradas_pagina, i);

            if (pagina->marco == -1) {
                int marco = obtener_marco_por_pid(pid);
                if (marco == -1) {
                    log_error(logger_memoria, "No hay marcos libres para desuspender PID %d", pid);
                    return;
                }

                void *contenido = cargar_pagina_desde_swap(pid, pagina->numero_pagina);

                log_info(logger_memoria, "marco %d y contenido %p", marco, contenido);

                if (!contenido) {
                    log_error(logger_memoria, "No se pudo recuperar PID %d - Página %d desde SWAP", pid, pagina->numero_pagina);
                    marcos_libres[marco] = false; // liberá el marco porque no lo usaste
                    continue;
                }

                memcpy(memoria_principal + marco * config_data_memoria.TAM_PAGINA,
                       contenido, config_data_memoria.TAM_PAGINA);
                free(contenido);

                pagina->marco = marco;
                pagina->usado = 1;
                marcos_libres[marco] = false;

                log_info(logger_memoria, "PID %d - Página %d traída de SWAP a marco %d",
                         pid, pagina->numero_pagina, marco);
            }
        }
    } else {
        for (int i = 0; i < list_size(tabla->contenido.tablas_hijas); i++) {
            t_nivel_tabla *subtabla = list_get(tabla->contenido.tablas_hijas, i);
            reanudar_proceso(pid, subtabla);
        }
    }
}

void* cargar_pagina_desde_swap(int pid, int nro_pagina) {
    pthread_mutex_lock(&swap->mutex);

    for (int i = 0; i < list_size(paginas_en_swap); i++) {
        t_pagina_swap *pag = list_get(paginas_en_swap, i);
        if (!pag) continue;
        if (pag->pid == pid && pag->nro_pagina == nro_pagina) {

            if (pag->frame_swap < 0 || pag->frame_swap >= swap->cant_frames) {
                log_error(logger_memoria, "Frame SWAP fuera de rango (pid %d, pag %d, frame %d)",
                          pid, nro_pagina, pag->frame_swap);
                pthread_mutex_unlock(&swap->mutex);
                return NULL;
            }

            void *contenido = malloc(swap->tam_pagina);
            if (!contenido) { pthread_mutex_unlock(&swap->mutex); return NULL; }

            if (fseek(swap->archivo, (long)pag->frame_swap * (long)swap->tam_pagina, SEEK_SET) != 0) {
                log_error(logger_memoria, "fseek fallo (pid %d, pag %d)", pid, nro_pagina);
                free(contenido);
                pthread_mutex_unlock(&swap->mutex);
                return NULL;
            }

            usleep((useconds_t)config_data_memoria.RETARDO_SWAP*1000); 
            size_t leidos = fread(contenido, swap->tam_pagina, 1, swap->archivo);
            if (leidos != 1) {
                log_error(logger_memoria, "fread incompleto (pid %d, pag %d)", pid, nro_pagina);
                free(contenido);
                pthread_mutex_unlock(&swap->mutex);
                return NULL;
            }

            pthread_mutex_unlock(&swap->mutex);
            return contenido;
        }
    }

    pthread_mutex_unlock(&swap->mutex);
    return NULL; // no estaba en SWAP
}


// Finaliza un proceso: libera marcos, elimina entradas del diccionario, libera la tabla de paginas y limpia swap (opcional)
void finalizar_proceso(int pid) {
    char* clave = string_itoa(pid);
    
    eliminar_tabla_paginas(pid);

    pthread_mutex_lock(&pseudocodigo_mtx);
    t_list* instrucciones = dictionary_remove(pseudocodigo, clave);
    pthread_mutex_unlock(&pseudocodigo_mtx);
    
    pthread_mutex_lock(&metricas_mtx);
    t_metricas_proceso* metricas = dictionary_remove(metricas_por_pid, clave);
    pthread_mutex_unlock(&metricas_mtx);
    
    log_info(logger_memoria, "## PID: %d - Proceso Destruido - Métricas - Acc.T.Pag: %d; Inst.Sol.: %d; SWAP: %d; Mem.Prin.: %d; Lec.Mem.: %d; Esc.Mem.: %d",
         pid, metricas->accesos_tablas_paginas, metricas->instrucciones_solicitadas,
         metricas->bajadas_a_swap, metricas->subidas_a_memoria,
         metricas->lecturas_memoria, metricas->escrituras_memoria);

    free(metricas);

    free(clave);

    
    liberar_marcos_de_pid(pid);
    liberar_paginas_swap(pid);

    if (instrucciones) list_destroy_and_destroy_elements(instrucciones, free);
    log_info(logger_memoria, "PID %d finalizado y memoria liberada", pid);
}

void procesar_finalizacion_proceso(t_paquete_kernel* paquete, int cliente) {
    int pid;
    memcpy(&pid, paquete->buffer->stream, sizeof(int));
    log_info(logger_memoria, "Solicitud de finalización de PID %d", pid);

    finalizar_proceso(pid);
    
    int respuesta = 1;
    send(cliente, &respuesta, sizeof(int), 0);
}

//CPU le solicita a memoria una lectura de memoria a una dirección física
void recibir_lectura_memoria(int socket, t_paquete_CPU* paquete) {
    int pid;
    char* direccion_fisica_str;
    char* tamanio_str;
    int direccion_fisica;
    int tamanio;

    int desplazamiento = 0;
    //paquete->buffer->stream = malloc(paquete->buffer->size);

    memcpy(&pid, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    int dir_len = 0;
    memcpy(&dir_len, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    direccion_fisica_str = malloc(dir_len + 1);
    memcpy(direccion_fisica_str, paquete->buffer->stream + desplazamiento, dir_len);
    direccion_fisica_str[dir_len] = '\0';
    desplazamiento += dir_len;

    int tam_len = 0;
    memcpy(&tam_len, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    tamanio_str = malloc(tam_len + 1);
    memcpy(tamanio_str, paquete->buffer->stream + desplazamiento, tam_len);
    tamanio_str[tam_len] = '\0';

    tamanio = atoi(tamanio_str);

    // Parsear dirección física: "5/3"
    int marco, desplazamiento_memoria;
    sscanf(direccion_fisica_str, "%d/%d", &marco, &desplazamiento_memoria);
    direccion_fisica = marco * config_data_memoria.TAM_PAGINA + desplazamiento_memoria;

    if (direccion_fisica + tamanio > config_data_memoria.TAM_MEMORIA) {
        log_error(logger_memoria, "PID %d intento de lectura fuera de rango!", pid);
    }

    free(direccion_fisica_str);
    free(tamanio_str);

    char* contenido = malloc(tamanio + 1);
    memcpy(contenido, memoria_principal + direccion_fisica, tamanio);
    contenido[tamanio] = '\0';

    log_info(logger_memoria, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d", pid, direccion_fisica, tamanio);

    // Enviar a CPU
    enviar_paquete_instruccion(socket, contenido, R_MEM, logger_memoria, config_data_memoria.RETARDO_MEMORIA);

    // Metricas
    pthread_mutex_lock(&metricas_mtx);
    char* clave = string_itoa(pid);
    t_metricas_proceso* m = dictionary_get(metricas_por_pid, clave);
    m->lecturas_memoria++;
    m->accesos_tablas_paginas++;
    free(clave);
    pthread_mutex_unlock(&metricas_mtx);

    free(contenido);
}

// CPU le solicita a memoria una escritura a una dirección física
void recibir_escritura_memoria(int socket, t_paquete_CPU* paquete) {
    int pid;
    char* direccion_fisica_str;
    char* contenido;

    int desplazamiento = 0;

    memcpy(&pid, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    //Dirección física
    int df_len;
    memcpy(&df_len, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    direccion_fisica_str = malloc(df_len + 1);
    memcpy(direccion_fisica_str, paquete->buffer->stream + desplazamiento, df_len);
    direccion_fisica_str[df_len] = '\0';
    desplazamiento += df_len;

    // Contenido (como string)
    int tamanio_len;
    memcpy(&tamanio_len, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    contenido = malloc(tamanio_len + 1);
    memcpy(contenido, paquete->buffer->stream + desplazamiento, tamanio_len);
    contenido[tamanio_len] = '\0';
    desplazamiento += tamanio_len;

    int marco, desplazamiento_memoria;
    sscanf(direccion_fisica_str, "%d/%d", &marco, &desplazamiento_memoria);
    int direccion_fisica = marco * config_data_memoria.TAM_PAGINA + desplazamiento_memoria;

    if (direccion_fisica + tamanio_len > config_data_memoria.TAM_MEMORIA) {
        log_error(logger_memoria, "PID %d intentó escribir fuera de rango: DF %d + %d > %d", pid, direccion_fisica, tamanio_len, config_data_memoria.TAM_MEMORIA);
    }

    // Escribir en memoria
    memcpy(memoria_principal + direccion_fisica, contenido, tamanio_len);

    // Marcar bit de modificado para la parte de suspencion
    char* pid_str = string_itoa(pid);
    pthread_mutex_lock(&tabla_mxt);
    t_nivel_tabla* tabla = dictionary_get(tablas_por_proceso, pid_str);
    pthread_mutex_unlock(&tabla_mxt);
    marcar_modificado_en_tabla(tabla, marco);
    

    // Métricas
    pthread_mutex_lock(&metricas_mtx);
    t_metricas_proceso* m = dictionary_get(metricas_por_pid, pid_str);
    m->escrituras_memoria++;
    m->accesos_tablas_paginas++;
    pthread_mutex_unlock(&metricas_mtx);

    free(pid_str);
    log_info(logger_memoria, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d", pid, direccion_fisica, tamanio_len);

    char* ok = strdup("OK");
    enviar_paquete_instruccion(socket, ok, OK, logger_memoria, config_data_memoria.RETARDO_MEMORIA);
    free(ok);

    free(direccion_fisica_str);
    free(contenido);
}

// marca cuales fueros las hojas modificadas en la tabla de paginas
void marcar_modificado_en_tabla(t_nivel_tabla* tabla, int marco) {
    if (tabla->es_hoja) {
        for (int i = 0; i < list_size(tabla->contenido.entradas_pagina); i++) {
            t_entrada_pagina* entrada = list_get(tabla->contenido.entradas_pagina, i);
            if (entrada->marco == marco) {
                entrada->modificado = true;
                return;
            }
        }
    } else {
        for (int i = 0; i < list_size(tabla->contenido.tablas_hijas); i++) {
            marcar_modificado_en_tabla(list_get(tabla->contenido.tablas_hijas, i), marco);
        }
    }
}

// la CPU solicita la lectura completa de una página
void recibir_pagina_completa(int socket, t_paquete_CPU* paquete) {
    int pid;
    int marco;

    recv(socket, &(paquete->buffer->size), sizeof(int), MSG_WAITALL);
    paquete->buffer->stream = malloc(paquete->buffer->size);
    recv(socket, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL);

    int desplazamiento = 0;

    memcpy(&pid, paquete->buffer->stream + desplazamiento, sizeof(int));

    memcpy(&marco, paquete->buffer->stream + desplazamiento, sizeof(int));

    int direccion_fisica = marco * config_data_memoria.TAM_PAGINA;

    if (direccion_fisica + config_data_memoria.TAM_PAGINA > config_data_memoria.TAM_MEMORIA) {
        log_error(logger_memoria, "PID %d intento de leer página completa fuera de rango", pid);
        return;
    }

    // Leer contenido de la página
    char* contenido = malloc(config_data_memoria.TAM_PAGINA + 1);
    memcpy(contenido, memoria_principal + direccion_fisica, config_data_memoria.TAM_PAGINA);
    contenido[config_data_memoria.TAM_PAGINA] = '\0';

    log_info(logger_memoria, "## PAG_COMPLETA - PID: %d - Marco: %d - Tamaño: %d",
             pid, marco, config_data_memoria.TAM_PAGINA);

    enviar_paquete_instruccion(socket, contenido, PAG_COMPLETA, logger_memoria, config_data_memoria.RETARDO_MEMORIA);

    // Metrica
    pthread_mutex_lock(&metricas_mtx);
    char* clave = string_itoa(pid);
    t_metricas_proceso* m = dictionary_get(metricas_por_pid, clave);
    m->lecturas_memoria++;
    m->accesos_tablas_paginas++;
    pthread_mutex_unlock(&metricas_mtx);
    free(clave);

    free(contenido);
}

t_entrada_pagina* buscar_entrada_pagina(int pid, char** tokens) {
    pthread_mutex_lock(&tabla_mxt);

    char* pid_str = string_itoa(pid);
    t_nivel_tabla* actual = dictionary_get(tablas_por_proceso, pid_str);
    free(pid_str);

    if (!actual) {
        pthread_mutex_unlock(&tabla_mxt);
        log_error(logger_memoria, "PID %d no tiene tabla raíz cargada", pid);
        return NULL;
    }


    for (int i = 0; i < config_data_memoria.CANTIDAD_NIVELES - 1; i++) {
        int idx = atoi(tokens[i]);

        actual = list_get(actual->contenido.tablas_hijas, idx);
        if (!actual) {
            pthread_mutex_unlock(&tabla_mxt);
            log_error(logger_memoria, "PID %d - Tabla hija nula en nivel %d", pid, i + 1);
            return NULL;
        }

        retardo(config_data_memoria.RETARDO_MEMORIA);
    }

    // Accedemos a la tabla de páginas final
    int entrada_idx = atoi(tokens[config_data_memoria.CANTIDAD_NIVELES - 1]);
    if (entrada_idx >= list_size(actual->contenido.entradas_pagina)) {
        pthread_mutex_unlock(&tabla_mxt);
        log_error(logger_memoria, "PID %d - Índice de página fuera de rango: %d", pid, entrada_idx);
        return NULL;
    }

    log_info(logger_memoria, "PID %d - Índice de página: %d", pid, entrada_idx);
    t_entrada_pagina* entrada = list_get(actual->contenido.entradas_pagina, entrada_idx);
    pthread_mutex_unlock(&tabla_mxt);

    return entrada;
}

// La CPU solicita la direccion fisica de un marco a partir de una dirección lógica
void recibir_marco(int socket, t_paquete_CPU* paquete) {
    int desplazamiento = 0;

    int pid;
    memcpy(&pid, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    int str_len;
    memcpy(&str_len, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    // Leer direccion_logica
    char* direccion_logica = malloc(str_len + 1);
    memcpy(direccion_logica, paquete->buffer->stream + desplazamiento, str_len);
    direccion_logica[str_len] = '\0';

 
    char** tokens = string_split(direccion_logica, "/");


    int cant_tokens = 0;
    while (tokens[cant_tokens]) cant_tokens++;

    if (cant_tokens < config_data_memoria.CANTIDAD_NIVELES + 1) {
        log_error(logger_memoria, "PID %d - Dirección lógica malformada: %s", pid, direccion_logica);
        free(direccion_logica);
        string_iterate_lines(tokens, (void (*)(char*)) free);
        free(tokens);
        return;
    }

    t_entrada_pagina* entrada = buscar_entrada_pagina(pid, tokens);
    if (!entrada) {
        log_error(logger_memoria, "PID %d - Entrada inválida", pid);
        free(direccion_logica);
        string_iterate_lines(tokens, (void (*)(char*)) free);
        free(tokens);
        return;
    }

    int marco = entrada->marco;
    int cantidad_marcos = config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA;

    if (marco < 0 || marco >= cantidad_marcos) {
        log_error(logger_memoria, "PID %d - Marco inválido en entrada: %d", pid, marco);
        free(direccion_logica);
        string_iterate_lines(tokens, (void (*)(char*)) free);
        free(tokens);
        return;
    }

    log_info(logger_memoria, "## MARCO - PID: %d - Marco: %d", pid, marco);

    // Métricas
    pthread_mutex_lock(&metricas_mtx);
    char* clave = string_itoa(pid);
    t_metricas_proceso* m = dictionary_get(metricas_por_pid, clave);
    m->accesos_tablas_paginas++;
    pthread_mutex_unlock(&metricas_mtx);

 
    char* marco_str = string_itoa(marco);
    enviar_paquete_instruccion(socket, marco_str, MARCO, logger_memoria, 0);

    free(clave);
    free(marco_str);
    free(direccion_logica);
    string_iterate_lines(tokens, (void (*)(char*)) free);
    free(tokens);
}

// Se actualiza el contenido de un marco en memoria
void recibir_actualizar_memoria(int socket, t_paquete_CPU* paquete) {

    int desplazamiento = 0;

    int pid;
    memcpy(&pid, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    int marco;
    memcpy(&marco, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    int contenido_len;
    memcpy(&contenido_len, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    char* contenido = malloc(contenido_len + 1);
    memcpy(contenido, paquete->buffer->stream + desplazamiento, contenido_len);
    contenido[contenido_len] = '\0';

    // Calcular dirección física
    int direccion_fisica = marco * config_data_memoria.TAM_PAGINA;

    if (direccion_fisica + contenido_len > config_data_memoria.TAM_MEMORIA) {
        log_error(logger_memoria, "PID %d intento ACTUALIZAR_MEM fuera de rango!", pid);
        free(contenido);
        return;
    }

    memcpy(memoria_principal + direccion_fisica, contenido, contenido_len);


    log_info(logger_memoria, "## Actualizar Memoria - PID: %d - Marco: %d - Tamaño: %d - Contenido: %s",
             pid, marco, contenido_len, contenido);

    // Marcar bit de modificado
    char* pid_str = string_itoa(pid);
    pthread_mutex_lock(&tabla_mxt);
    t_nivel_tabla* tabla = dictionary_get(tablas_por_proceso, pid_str);
    pthread_mutex_unlock(&tabla_mxt);
    if (tabla) marcar_modificado_en_tabla(tabla, marco);
    free(pid_str);

    // Enviar OK
    char* ok = strdup("OK");
    enviar_paquete_instruccion(socket, ok, OK, logger_memoria, config_data_memoria.RETARDO_MEMORIA);

    // Metricas
    pthread_mutex_lock(&metricas_mtx);
    char* clave = string_itoa(pid);
    t_metricas_proceso* m = dictionary_get(metricas_por_pid, clave);
    m->accesos_tablas_paginas++;
    m->escrituras_memoria++;
    free(clave);
    pthread_mutex_unlock(&metricas_mtx);

    free(contenido);
    free(ok);
}

void procesar_suspension_proceso(t_paquete_kernel* paquete, int cliente_kernel) {
    pthread_mutex_lock(&suspencion_mtx);
    int pid;
    memcpy(&pid, paquete->buffer->stream, sizeof(int));
    log_info(logger_memoria, "Solicitud de suspensión de PID %d", pid);

    char *pid_str = string_itoa(pid);

    pthread_mutex_lock(&tabla_mxt);
    t_nivel_tabla *tabla_raiz = dictionary_get(tablas_por_proceso, pid_str);
    pthread_mutex_unlock(&tabla_mxt);
    
    
    suspender_proceso(pid, tabla_raiz); 

    // Metricas
    pthread_mutex_lock(&metricas_mtx);
    t_metricas_proceso* metricas = dictionary_get(metricas_por_pid, pid_str);
    if (metricas) {
        metricas->bajadas_a_swap++;
        metricas->accesos_tablas_paginas++;
        metricas->lecturas_memoria++;
    }
    pthread_mutex_unlock(&metricas_mtx);

    free(pid_str);
    int respuesta = 1;
    send(cliente_kernel, &respuesta, sizeof(int), 0);

    pthread_mutex_unlock(&suspencion_mtx);
}


void procesar_desuspension_proceso(t_paquete_kernel* paquete, int cliente_kernel) {
    int pid, tamanio;
    int desplazamiento = 0;

    memcpy(&pid, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(&tamanio, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

        

    log_info(logger_memoria, "Solicitud de des-suspensión de PID %d", pid);

    
    char *pid_str = string_itoa(pid);
    pthread_mutex_lock(&tabla_mxt);
    t_nivel_tabla *tabla_raiz = dictionary_get(tablas_por_proceso, pid_str);
    pthread_mutex_unlock(&tabla_mxt);

    pthread_mutex_lock(&suspencion_mtx);
    reanudar_proceso(pid, tabla_raiz); 
    pthread_mutex_unlock(&suspencion_mtx);

    // Metricas
    pthread_mutex_lock(&metricas_mtx);
    t_metricas_proceso* metricas = dictionary_get(metricas_por_pid, pid_str);
    if (metricas) {
        metricas->subidas_a_memoria++;
        metricas->accesos_tablas_paginas++;
        metricas->escrituras_memoria++;
    }
    pthread_mutex_unlock(&metricas_mtx);

    free(pid_str);

    int respuesta = 1;
    send(cliente_kernel, &respuesta, sizeof(int), 0);
}

void dump_memoria(t_paquete_kernel* paquete, int cliente_kernel) {
    
    int pid, tamanio;
    int desplazamiento = 0;

    memcpy(&pid, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(&tamanio, paquete->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    pthread_mutex_lock(&tabla_mxt);

    log_info(logger_memoria, "## PID: %d - Memory Dump solicitado", pid);

    dump_proceso(pid);
    pthread_mutex_unlock(&tabla_mxt);

    // Metricas
    pthread_mutex_lock(&metricas_mtx);
    char* pid_str = string_itoa(pid);
    t_metricas_proceso* metricas = dictionary_get(metricas_por_pid, pid_str);
        metricas->accesos_tablas_paginas++;
        metricas->lecturas_memoria++;
    free(pid_str);
    pthread_mutex_unlock(&metricas_mtx);

    int respuesta = 1;
    send(cliente_kernel, &respuesta, sizeof(int), 0);
}

//Se envia todo el contenido de una página a la CPU
void recibir_pagina(int socket, t_paquete_CPU* paquete) {
    int pid, marco;

    int desp = 0;
    memcpy(&pid, paquete->buffer->stream + desp, sizeof(int));
    desp += sizeof(int);
    memcpy(&marco, paquete->buffer->stream + desp, sizeof(int));

    if (marco < 0 || marco >= (config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA)) {
        log_error(logger_memoria, "PID %d intento acceder a marco inválido: %d", pid, marco);
        return;
    }

    int direccion_fisica = marco * config_data_memoria.TAM_PAGINA;

    // Reservar y copiar el contenido de la página
    char* contenido = malloc(config_data_memoria.TAM_PAGINA + 1);

    pthread_mutex_lock(&tabla_mxt);
    memcpy(contenido, memoria_principal + direccion_fisica, config_data_memoria.TAM_PAGINA);
    pthread_mutex_unlock(&tabla_mxt);

    contenido[config_data_memoria.TAM_PAGINA] = '\0'; // por seguridad si es string

    log_info(logger_memoria, "PID %d - Marco %d - Página leída: %s", pid, marco, contenido);

    enviar_paquete_instruccion(socket, contenido, PAGINA, logger_memoria, config_data_memoria.RETARDO_MEMORIA);

    // Metricas
    pthread_mutex_lock(&metricas_mtx);
    char* pid_str = string_itoa(pid);
    t_metricas_proceso* metricas = dictionary_get(metricas_por_pid, pid_str);
        metricas->accesos_tablas_paginas++;
        metricas->lecturas_memoria++;
    free(pid_str);
    pthread_mutex_unlock(&metricas_mtx);

    free(contenido);
}

// Finalizar todas las estructuras de memoria y swap
void finalizar_memoria() {
    finalizar_swap();
    free(memoria_principal);
    free(marcos_libres);

    //Destruir Diccionarios
    dictionary_destroy(marcos_por_pid);
    dictionary_destroy(tablas_por_proceso);
    dictionary_destroy(metricas_por_pid);

    // Destruir mutex
    pthread_mutex_destroy(&pseudocodigo_mtx);
    pthread_mutex_destroy(&metricas_mtx);
    pthread_mutex_destroy(&tabla_mxt);
    pthread_mutex_destroy(&marcos_mtx);
    pthread_mutex_destroy(&suspencion_mtx);

    log_destroy(logger_memoria);
}


void finalizar_swap() {
    pthread_mutex_lock(&swap->mutex);

    fclose(swap->archivo);
    free(swap->bitmap_frames);
    if (paginas_en_swap) {
        list_destroy_and_destroy_elements(paginas_en_swap, free);
        paginas_en_swap = NULL;
    }

    pthread_mutex_unlock(&swap->mutex);
    pthread_mutex_destroy(&swap->mutex);
    free(swap);
}

static void escribir_paginas_dump(t_nivel_tabla* nivel, FILE* dump, int* paginas_escritas_en_memoria, int* total_paginas) {
    if (nivel->es_hoja) {
        for (int i = 0; i < list_size(nivel->contenido.entradas_pagina); i++) {
            t_entrada_pagina* entrada = list_get(nivel->contenido.entradas_pagina, i);
            (*total_paginas)++;

            if (entrada->marco != -1) {
                void* direccion = memoria_principal + entrada->marco * config_data_memoria.TAM_PAGINA;
                fwrite(direccion, 1, config_data_memoria.TAM_PAGINA, dump);
                (*paginas_escritas_en_memoria)++;
                log_info(logger_memoria, "Dump: página %d escrita desde marco %d", entrada->numero_pagina, entrada->marco);
            } else {
                char* vacio = calloc(1, config_data_memoria.TAM_PAGINA);
                fwrite(vacio, 1, config_data_memoria.TAM_PAGINA, dump);
                free(vacio);
                log_info(logger_memoria, "Dump: página %d no está en memoria, escrita vacía", entrada->numero_pagina);
            }
        }
    } else {
        for (int i = 0; i < list_size(nivel->contenido.tablas_hijas); i++) {
            escribir_paginas_dump(list_get(nivel->contenido.tablas_hijas, i), dump, paginas_escritas_en_memoria, total_paginas);
        }
    }
}



void dump_proceso(int pid) {
    char* pid_str = string_itoa(pid);
    t_nivel_tabla* tabla = dictionary_get(tablas_por_proceso, pid_str);
    free(pid_str);

    if (!tabla) {
        log_error(logger_memoria, "No existe el proceso PID %d para hacer dump", pid);
        return;
    }

    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    char timestamp[20];
    strftime(timestamp, sizeof(timestamp), "%Y%m%d%H%M%S", tm_info);

    char path[256];
    sprintf(path, "%s%d-%s.dmp", config_data_memoria.DUMP_PATH, pid, timestamp);

    FILE* dump = fopen(path, "wb");
    if (!dump) {
        log_error(logger_memoria, "No se pudo crear archivo dump en %s", path);
        return;
    }

    log_info(logger_memoria, "Iniciando dump de memoria para PID %d en %s", pid, path);

    int paginas_en_memoria = 0;
    int total_paginas = 0;


    escribir_paginas_dump(tabla, dump, &paginas_en_memoria, &total_paginas);

    fclose(dump);

    log_info(logger_memoria, "Dump finalizado para PID %d. Total de páginas: %d",
             pid, total_paginas);
}

void liberar_paginas_swap(int pid) {
    pthread_mutex_lock(&swap->mutex);

    for (int i = 0; i < list_size(paginas_en_swap); ) {
        t_pagina_swap *pag = list_get(paginas_en_swap, i);
        if (pag->pid == pid) {
            swap->bitmap_frames[pag->frame_swap] = false;
            list_remove(paginas_en_swap, i);
            free(pag);
        } else {
            i++;
        }
    }

    pthread_mutex_unlock(&swap->mutex);
}

int obtener_marco_libre_global() {
    for (int i = 0; i < total_marcos; i++) {
        if (marcos_libres[i]) {
            marcos_libres[i] = false;
            return i;
        }
    }
    return -1; 
}

int obtener_marco_por_pid(int pid) {
    int marco = obtener_marco_libre_global();
    if (marco == -1) {
        return -1; 
    }

    char *pid_str = string_itoa(pid);
    pthread_mutex_lock(&marcos_mtx);
    t_list *lista_marcos = dictionary_get(marcos_por_pid, pid_str);
    pthread_mutex_unlock(&marcos_mtx);

    if (!lista_marcos) {
        lista_marcos = list_create();
        pthread_mutex_lock(&marcos_mtx);
        dictionary_put(marcos_por_pid, pid_str, lista_marcos);
        pthread_mutex_unlock(&marcos_mtx);
    }

    int *marco_ptr = malloc(sizeof(int));
    *marco_ptr = marco;
    list_add(lista_marcos, marco_ptr);

    free(pid_str);
    return marco;
}

void liberar_marcos_de_pid(int pid) {
    char *pid_str = string_itoa(pid);
    pthread_mutex_lock(&marcos_mtx);
    t_list *lista_marcos = dictionary_remove(marcos_por_pid, pid_str);
    pthread_mutex_unlock(&marcos_mtx);
    if (!lista_marcos) {
        free(pid_str);
        return;
    }

    for (int i = 0; i < list_size(lista_marcos); i++) {
        int *marco = list_get(lista_marcos, i);
        marcos_libres[*marco] = true;
    }

    list_destroy_and_destroy_elements(lista_marcos, free);
    free(pid_str);
}
