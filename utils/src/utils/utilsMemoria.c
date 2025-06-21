#include "utilsMemoria.h"

pthread_mutex_t tabla_mxt;
pthread_mutex_t id_tabla_mxt;
t_dictionary* procesos_en_memoria;  
int contador_id_tabla;
t_dictionary *marcos_por_pid;     // Diccionario PID → lista de marcos asignados
bool* marcos_libres; // Bitmap de marcos
int total_marcos;

config_memoria inicializarConfiguracionMemoria(){
    // creo el config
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

    // Asociamos el socket a un puerto

    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

    // Escuchamos las conexiones entrantes

    listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(servinfo);

    printf("Memoria lista para recibir Cliente\n");

    return socket_servidor;
}


void handshake_recibidos(int respuesta_recibida, int cliente){
    int respuesta = 0;
    int handshake = 3;
    
    recv(cliente, &respuesta, sizeof(int), MSG_WAITALL);

    if (respuesta != respuesta_recibida) { // comparo lo recibido con lo esperado
        handshake = -1; // -1 si hay error
        send(cliente,&handshake, sizeof(int), 0);
        close(cliente);
        perror("Error en el Handshake \n");
        return;
        // cerrar el programa
    }

    send(cliente,&handshake, sizeof(int), 0);
    printf("Hanshake finalizado \n");
}

t_paquete_kernel* recibir_paquete_kernel(int cliente_kernel){

    
    t_paquete_kernel* paquete = malloc(sizeof(t_paquete_kernel));
    paquete->buffer = malloc(sizeof(t_buffer));

    recv(cliente_kernel, &paquete->codigo_operacion, sizeof(paquete->codigo_operacion), MSG_WAITALL);

    return paquete;
}

t_paquete_CPU* recibir_paquete_cpu(int cliente_CPU){

    
    t_paquete_CPU* paquete = malloc(sizeof(t_paquete_CPU));
    paquete->buffer = malloc(sizeof(t_buffer));
    
    recv(cliente_CPU, &paquete->codigo_operacion, sizeof(paquete->codigo_operacion), MSG_WAITALL);

    return paquete;
}


void almacenar_pseudocodigo(int pid, char* codigo_operacion, t_dictionary* pseudocodigo) {
    t_list* lista_instrucciones = list_create();
   
    char* token = strtok(codigo_operacion, "\n");
    while (token != NULL) {
        list_add(lista_instrucciones, strdup(token));
        token = strtok(NULL, "\n");
    }

    dictionary_put(pseudocodigo, string_itoa(pid), lista_instrucciones);
}

// **Mockear inicialización de proceso (siempre responde "OK")**
void crear_proceso(int pid, char* codigo_operacion, int cliente, t_dictionary* pseudocodigo, t_log* logger_memoria) {
    almacenar_pseudocodigo(pid, codigo_operacion, pseudocodigo);

    t_nivel_tabla* tabla_raiz = crear_tabla_nivel(0);//Creo las tablas de manera dinamica desde el nivel 0

    Proceso* nuevo_proceso = malloc(sizeof(Proceso));
    nuevo_proceso-> pid = pid;
    nuevo_proceso ->tabla_paginas = tabla_raiz;
    // Log obligatorio
    log_info(logger_memoria, "## PID: %d - Proceso Creado - Mock de Memoria", pid);

    int respuesta = 1; // 1 == OK
    send(cliente, &respuesta, sizeof(int), 0); // Simulación de respuesta al Kernel
}

// **Deserializar mensaje de Kernel con pseudocódigo**
char* deserializar_crear_proceso(t_buffer* buffer, int* pid) {
    int desplazamiento = 0;

    memcpy(pid, buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    int longitud = 0;
    memcpy(&longitud, buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    char* pseudo_codigo = malloc(longitud + 1);
    memcpy(pseudo_codigo, buffer->stream + desplazamiento, longitud);
    pseudo_codigo[longitud] = '\0';

    return pseudo_codigo;
}

//  **Procesar mensaje recibido del Kernel**
void procesar_creacion_proceso(t_paquete_kernel* paquete, int cliente_kernel, t_dictionary* pseudocodigo, t_log* logger_memoria) {
    int pid;
    char* pseudo_codigo = deserializar_crear_proceso(paquete->buffer, &pid);
    crear_proceso(pid, pseudo_codigo, cliente_kernel, pseudocodigo, logger_memoria);
    free(pseudo_codigo);
}

int generar_id_tabla(){
    pthread_mutex_lock(&id_tabla_mxt);
    int nuevo_id = contador_id_tabla;
    contador_id_tabla ++;
    pthread_mutex_unlock(&id_tabla_mxt);
    return nuevo_id;
}

// Crea una tabla de páginas multinivel desde nivel_actual hasta el final
// Devuelve un puntero a t_nivel_tabla que puede tener subtablas o páginas

t_nivel_tabla* crear_tabla_nivel(int nivel_actual) {
    t_nivel_tabla* tabla = malloc(sizeof(t_nivel_tabla));
    tabla->id_tabla = generar_id_tabla();
    tabla->nivel = nivel_actual;
    tabla->entradas = list_create();

    for (int i = 0; i < config_data_memoria.ENTRADAS_POR_TABLA; i++) {
        if (nivel_actual == config_data_memoria.CANTIDAD_NIVELES- 1) {
            // Nivel más bajo antes del offset: agregar páginas
            t_entrada_pagina* entrada = malloc(sizeof(t_entrada_pagina));
            entrada->nro_pagina = i;
            entrada->presente = 0;
            entrada->marco = -1;
            entrada->uso = 0;
            entrada->modificado = 0;
            list_add(tabla->entradas, entrada);
        } else {
            // Nivel intermedio: agregar otra subtabla
            t_nivel_tabla* subtabla = crear_tabla_nivel(nivel_actual + 1);
            list_add(tabla->entradas, subtabla);
        }
    }

    return tabla;
}

void deserializar_buffer(int cliente, t_paquete_CPU* paquete, int* pid, int* tid, int* pc){

    recv(cliente, &(paquete->buffer->size), sizeof(int), MSG_WAITALL);

    paquete->buffer->stream = malloc(paquete->buffer->size);

    recv(cliente, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL);

    int desplazamiento = 0;

    memcpy(pid, paquete->buffer->stream + desplazamiento, sizeof(int)); // primero recibo pid
    desplazamiento += sizeof(int);

    memcpy(tid, paquete->buffer->stream + desplazamiento, sizeof(int)); // segundo recibo tid
    desplazamiento += sizeof(int);

    memcpy(pc, paquete->buffer->stream + desplazamiento, sizeof(int)); // tercero recibo pc
}

void enviar_instruccion(int cliente_CPU, t_paquete_CPU* paquete, t_log* logger_memoria){
    int pid, tid, pc;

    //Recibo el PC y el tid-pid del proceso
    deserializar_buffer(cliente_CPU, paquete, &pid, &tid, &pc);
    //Busco el pseudocodigo asociado al tid

    char* pid_tid_char = string_new();
    char* pid_c = string_itoa(pid);
    char* tid_c = string_itoa(tid);

    string_append(&pid_tid_char, pid_c);
    string_append(&pid_tid_char, "-");
    string_append(&pid_tid_char, tid_c);

    pthread_mutex_lock(&pseudocodigo_mtx);
        char* pseudocodigo_agregar = dictionary_get(pseudocodigo, pid_tid_char);
    pthread_mutex_unlock(&pseudocodigo_mtx);

    //Busco la linea solicitada del pseudocodigo

    char* path = string_new();

    string_append(&path, config_data_memoria.PATH_INSTRUCCIONES);
    string_append(&path, pseudocodigo_agregar);

    char* instruccion_a_enviar = buscar_instruccion_por_pc(path, pc);

    //logger_memoria OBLIGATORIO

    log_info(logger_memoria, "## Obtener instrucción - (PID:TID) - (%d:%d) - Instrucción: %s", pid, tid, instruccion_a_enviar);

    //envio la instruccion a CPU

    enviar_paquete_instruccion(cliente_CPU, instruccion_a_enviar, logger_memoria, config_data_memoria.RETARDO_MEMORIA);

    free(instruccion_a_enviar);
    free(path);
    free(pid_c);
    free(tid_c);
}

char* buscar_instruccion_por_pc(char* filename, int pc) {
    FILE *archivo = fopen(filename, "r");
    if (archivo == NULL) {
        printf("Error al abrir el archivo.\n");
        return NULL;
    }

    char linea[100];
    int contadorLinea = 0;  // Empieza desde 0

    while (fgets(linea, sizeof(linea), archivo) != NULL) {
        if (contadorLinea == pc) {
            fclose(archivo);
            linea[strcspn(linea, "\n")] = '\0'; // Quitar salto de línea

            char *instruccion = malloc(strlen(linea) + 1);
            if (instruccion != NULL) {
                strcpy(instruccion, linea);
            }
            return instruccion;
        }
        contadorLinea++;
    }

    printf("No se encontró la instrucción en el PC %d.\n", pc);
    fclose(archivo);
    return NULL;
}

void enviar_paquete_instruccion(int cliente, char* instruccion_a_enviar, t_log* logger_memoria, int retardo_time) {
    // Calcular longitud de la instrucción
    int longInstruccion = strlen(instruccion_a_enviar);  // No incluye '\0'

    // Reservar estructura del paquete
    t_paquete_CPU* paquete = malloc(sizeof(t_paquete_CPU));
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->codigo_operacion = P_INSTRUCCION;

    // Calcular el tamaño del buffer
    // Buffer tendrá: [longInstruccion (int)][cadena de instrucción]
    paquete->buffer->size = sizeof(int) + longInstruccion;
    paquete->buffer->stream = malloc(paquete->buffer->size);

    int desplazamiento = 0;

    // Copiamos la longitud de la instrucción (4 bytes)
    memcpy(paquete->buffer->stream + desplazamiento, &longInstruccion, sizeof(int));
    desplazamiento += sizeof(int);

    // Copiamos la cadena de la instrucción (sin '\0')
    memcpy(paquete->buffer->stream + desplazamiento, instruccion_a_enviar, longInstruccion);

    // Total: [OP_CODE (4)] [TAM_BUFFER (4)] [longInstruccion (4)] [cadena]
    int tamanio_total = sizeof(int) + sizeof(int) + paquete->buffer->size;
    void* stream_a_enviar = malloc(tamanio_total);

    int desplazamiento2 = 0;

    // Copiar código de operación (ej. P_INSTRUCCION)
    memcpy(stream_a_enviar + desplazamiento2, &(paquete->codigo_operacion), sizeof(int));
    desplazamiento2 += sizeof(int);

    // Copiar tamaño del buffer (4 bytes)
    memcpy(stream_a_enviar + desplazamiento2, &(paquete->buffer->size), sizeof(int));
    desplazamiento2 += sizeof(int);

    // Copiar el buffer completo [longInstruccion][cadena]
    memcpy(stream_a_enviar + desplazamiento2, paquete->buffer->stream, paquete->buffer->size);

    // Aplicar retardo si está configurado (simula acceso a memoria)
    retardo(retardo_time);

    // Enviar paquete por socket
    send(cliente, stream_a_enviar, tamanio_total, 0);

    // Liberar toda la memoria usada
    free(stream_a_enviar);
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
}

void retardo(int retardo_time){
    usleep(retardo_time * 1000);
}

void liberar_tabla_nivel(t_nivel_tabla* tabla) {
    if (!tabla) return;

    if (tabla->nivel == config_data_memoria.CANTIDAD_NIVELES - 1) {
        // Entradas de página
        for (int i = 0; i < list_size(tabla->entradas); i++) {
            t_entrada_pagina* pagina = list_get(tabla->entradas, i);
            free(pagina);
        }
    } else {
        // Subtablas
        for (int i = 0; i < list_size(tabla->entradas); i++) {
            t_nivel_tabla* subtabla = list_get(tabla->entradas, i);
            liberar_tabla_nivel(subtabla);
        }
    }

    list_destroy(tabla->entradas);
    free(tabla);
}

void eliminar_tabla_paginas(int pid) {
    // Convertir PID a string
    char* pid_str = string_itoa(pid);

    // Buscar y quitar el proceso del diccionario
    pthread_mutex_lock(&tabla_mxt);
    Proceso* proceso = dictionary_remove(procesos_en_memoria, pid_str);
    pthread_mutex_unlock(&tabla_mxt);
    free(pid_str);

    // Validar existencia
    if (proceso == NULL) {
        log_error(logger_memoria, "No se encontró el proceso PID %d en memoria", pid);
        return;
    }

    // Liberar la tabla de páginas recursivamente
    liberar_tabla_nivel(proceso->tabla_paginas);

    // Liberar la estructura del proceso
    free(proceso);

    log_info(logger_memoria, "Estructura de paginación liberada para el proceso PID %d", pid);
}

// Inicializa el proceso: le asigna marcos en memoria
void inicializar_proceso(int pid, int tamanio) {
    log_info(logger_memoria, "Inicializando proceso PID %d con tamaño %d bytes", pid, tamanio);
    int paginas_necesarias = (tamanio + config_data_memoria.TAM_PAGINA - 1) / config_data_memoria.TAM_PAGINA;

    int disponibles = 0;
    for (int i = 0; i < (config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA); i++)
        if (marcos_libres[i]) disponibles++;

    if (disponibles < paginas_necesarias) {
        log_warning(logger_memoria, "No hay marcos suficientes para PID %d (%d necesarios, %d libres)", pid, paginas_necesarias, disponibles);
        return;
    }

    t_list* lista_marcos = list_create();
    int asignados = 0;
    for (int i = 0; i < (config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA) && asignados < paginas_necesarias; i++) {
        if (marcos_libres[i]) {
            marcos_libres[i] = false;
            int* marco = malloc(sizeof(int));
            *marco = i;
            list_add(lista_marcos, marco);
            log_info(logger_memoria, "PID %d: se asignó marco %d", pid, i);
            asignados++;
        }
    }

    char* clave = string_itoa(pid);
    dictionary_put(marcos_por_pid, clave, lista_marcos);
    free(clave);
    log_info(logger_memoria, "PID %d inicializado con %d páginas", pid, paginas_necesarias);
}

/// Suspende un proceso: guarda sus páginas en swap y libera sus marcos
void suspender_proceso(int pid) {
    // Convertimos el PID a string para usarlo como clave del diccionario
    char* clave_pid = string_itoa(pid);  // 📌 porque los diccionarios de commons usan claves string

    // 1Obtenemos la lista de marcos asignados al proceso
    t_list* lista_marcos = dictionary_get(marcos_por_pid, clave_pid);  // 📦 buscamos marcos del proceso
    if (lista_marcos == NULL) {
        log_warning(logger_memoria, "PID %d no tiene marcos asignados", pid);  // ⚠️ por si ya fue eliminado
        free(clave_pid);
        return;
    }

    // Abrimos el archivo de swap en modo lectura/escritura binaria
    FILE* archivo_swap = fopen("swapfile.bin", "rb+");  // 🔄 abrir archivo binario existente
    if (archivo_swap == NULL) {
        log_error(logger_memoria, "No se pudo abrir swapfile.bin");  // ❌ si no existe o error de permisos
        free(clave_pid);
        return;
    }

    // Recorremos cada marco asignado y escribimos su contenido en el archivo de swap
    for (int i = 0; i < list_size(lista_marcos); i++) {
        int* marco = list_get(lista_marcos, i);  // ➡️ marco físico de memoria
        int pagina = i;  // 🧾 índice de la página lógica
        int offset = pid * 1000 + pagina * config_data_memoria.TAM_PAGINA;  // 📍posición en swapfile (por PID y página)

        // Esto es solo para simular contenido de memoria, más adelante lo vas a reemplazar por contenido real
        char contenido_falso[config_data_memoria.TAM_PAGINA];
        memset(contenido_falso, 'A' + (pid % 26), config_data_memoria.TAM_PAGINA);  // 🧪 pone letras 'A', 'B', etc., según el PID

        // Posicionarse en el lugar correcto del archivo y escribir contenido
        fseek(archivo_swap, offset, SEEK_SET);  // 📌 mover puntero a la posición deseada
        fwrite(contenido_falso, 1, config_data_memoria.TAM_PAGINA, archivo_swap);  // 📝 escribir datos binarios

        // Log informativo por cada página guardada
        log_info(logger_memoria, "PID %d: Página %d suspendida en swap (marco %d → offset %d)", pid, pagina, *marco, offset);

        marcos_libres[*marco] = true;  // marcar el marco como libre
    }

    fclose(archivo_swap);  // cerrar archivo

    // Liberamos recursos: destruimos la lista y quitamos al PID del diccionario
    list_destroy_and_destroy_elements(lista_marcos, free);  // libera cada int* adentro de la lista
    dictionary_remove(marcos_por_pid, clave_pid);           // elimina el PID del diccionario de marcos
    log_info(logger_memoria, "PID %d suspendido correctamente: marcos liberados y swap actualizado", pid);

    free(clave_pid);  // liberar memoria dinámica usada como clave
}

void reanudar_proceso(int pid, int tamanio) {
    // Calcular cuántas páginas necesita el proceso
    int paginas_necesarias = (tamanio + config_data_memoria.TAM_PAGINA - 1) / config_data_memoria.TAM_PAGINA;

    // Verificar que haya suficientes marcos libres
    int libres = 0;
    for (int i = 0; i < (config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA); i++)
        if (marcos_libres[i]) libres++;

    if (libres < paginas_necesarias) {
        log_warning(logger_memoria, "No hay marcos libres suficientes para reanudar PID %d", pid);
        return;
    }

    // Crear lista para guardar los marcos asignados
    t_list* lista_marcos = list_create();

    // Abrir el archivo swap para lectura
    FILE* archivo_swap = fopen("swapfile.bin", "rb");
    if (archivo_swap == NULL) {
        log_error(logger_memoria, "No se pudo abrir swapfile.bin");
        list_destroy(lista_marcos);
        return;
    }

    // Asignar marcos y leer contenido de swap
    int asignados = 0;
    for (int i = 0; i < (config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA) && asignados < paginas_necesarias; i++) {
        if (marcos_libres[i]) {
            marcos_libres[i] = false;

            // Calcular offset en el archivo swap
            int pagina = asignados;
            int offset = pid * 1000 + pagina * config_data_memoria.TAM_PAGINA;

            // Leer contenido del swap (por ahora simulado)
            char contenido[config_data_memoria.TAM_PAGINA];
            fseek(archivo_swap, offset, SEEK_SET);
            fread(contenido, 1, config_data_memoria.TAM_PAGINA, archivo_swap);

            // Loguear lo que hicimos (más adelante guardaríamos en memoria real)
            log_info(logger_memoria, "PID %d: Página %d reanudada desde swap (marco %d ← offset %d)", pid, pagina, i, offset);

            // Agregar marco a la lista
            int* marco = malloc(sizeof(int));
            *marco = i;
            list_add(lista_marcos, marco);

            asignados++;
        }
    }

    fclose(archivo_swap);

    // Guardar lista de marcos en el diccionario
    char* clave_pid = string_itoa(pid);
    dictionary_put(marcos_por_pid, clave_pid, lista_marcos);
    free(clave_pid);

    log_info(logger_memoria, "PID %d reanudado correctamente con %d páginas", pid, paginas_necesarias);
}
// Finaliza un proceso: libera marcos, elimina entradas del diccionario, libera la tabla de paginas y limpia swap (opcional)
void finalizar_proceso(int pid) {
    // Convertimos el PID a string para usarlo como clave
    char* clave_pid = string_itoa(pid);

    // Buscamos la lista de marcos asignados al proceso
    t_list* lista_marcos = dictionary_get(marcos_por_pid, clave_pid);
    if (lista_marcos == NULL) {
        log_warning(logger_memoria, "PID %d no tiene marcos asignados (ya finalizado?)", pid);
        free(clave_pid);
        return;
    }

    // Liberamos cada marco asociado
    for (int i = 0; i < list_size(lista_marcos); i++) {
        int* marco = list_get(lista_marcos, i);
        marcos_libres[*marco] = true;
    }

    list_destroy_and_destroy_elements(lista_marcos, free);
        dictionary_remove(marcos_por_pid, clave_pid);

    // Liberamos las tablas de paginas
    eliminar_tabla_paginas(pid);

    log_info(logger_memoria, "PID %d finalizado correctamente: marcos liberados y estructuras eliminadas", pid);

    // Liberamos la clave string
    free(clave_pid);
}

void inicializar_estructuras_memoria() {
    total_marcos = config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA;
    marcos_libres = malloc(total_marcos * sizeof(bool));

    if (marcos_libres == NULL) {
        log_error(logger_memoria, "Fallo al reservar memoria para marcos_libres");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < total_marcos; i++)
        marcos_libres[i] = true;
}
