#include "utilsMemoria.h"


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

t_paquete_cpu* recibir_paquete_cpu(int cliente_CPU){

    
    t_paquete_cpu* paquete = malloc(sizeof(t_paquete_cpu));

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



