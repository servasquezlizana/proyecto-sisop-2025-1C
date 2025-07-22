#include "utils.h"

/* FUNCIONES SOCKET */
int crear_conexion(char* ip, char* puerto, t_log * unLogger, char * conectado)
{
    struct addrinfo hints;
    struct addrinfo* server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    getaddrinfo(ip, puerto, &hints, &server_info);

    int socket_cliente = socket(server_info->ai_family,
                                server_info->ai_socktype,
                                server_info->ai_protocol);

    if (connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) != 0)
    {
        log_error(unLogger, "No se pudo conectar al servidor.");
        return -1;
    }

    log_info(unLogger, "Conectado al servidor %s", conectado);

    freeaddrinfo(server_info);

    return socket_cliente;
}

int iniciar_servidor(char* ip, char* puerto, t_log * unLogger, char * conectado)
{
    int socket_servidor;
    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(ip, puerto, &hints, &server_info);

    socket_servidor = socket(server_info->ai_family,
                             server_info->ai_socktype,
                             server_info->ai_protocol);

    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int)); // agregado para liberar puerto.

    bind(socket_servidor, server_info->ai_addr, server_info->ai_addrlen);

    listen(socket_servidor, SOMAXCONN);

    log_info(unLogger, "Servidor escuchando en %s", conectado);

    freeaddrinfo(server_info);

    return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log * unLogger)
{
    struct sockaddr_in dir_cliente;
    socklen_t tam_direccion = sizeof(struct sockaddr_in);
    int socket_cliente = accept(socket_servidor, (void*)&dir_cliente, &tam_direccion);

    if (socket_cliente != -1)
        log_info(unLogger, "Cliente conectado en canal");
    else
        log_error(unLogger, "Error al aceptar cliente en canal");

    return socket_cliente;
}

void liberar_conexion(int socket_cliente, t_log * unLogger)
{
    close(socket_cliente);
    log_info(unLogger, "Se cerró la conexión con socket %d", socket_cliente);
}


/* FUNCIONES PAQUETE */
t_paquete* crear_paquete(void)
{
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = PAQUETE;
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = 0;
    paquete->buffer->stream = NULL;
    return paquete;
}

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio)
{
    paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio);
    memcpy(paquete->buffer->stream + paquete->buffer->size, valor, tamanio);
    paquete->buffer->size += tamanio;
}

void* serializar_paquete(t_paquete* paquete, int bytes)
{
    void* magic = malloc(bytes);
    int offset = 0;

    memcpy(magic + offset, &(paquete->codigo_operacion), sizeof(op_code));
    offset += sizeof(op_code);
    memcpy(magic + offset, &(paquete->buffer->size), sizeof(int));
    offset += sizeof(int);
    memcpy(magic + offset, paquete->buffer->stream, paquete->buffer->size);

    return magic;
}

void enviar_paquete(t_paquete* paquete, int socket_cliente, t_log * unLogger)
{
    int bytes = paquete->buffer->size + sizeof(op_code) + sizeof(int);
    void* a_enviar = serializar_paquete(paquete, bytes);

    send(socket_cliente, a_enviar, bytes, 0);
    free(a_enviar);

    log_info(unLogger, "Paquete enviado con tamaño %d bytes", bytes);
}

void eliminar_paquete(t_paquete* paquete)
{
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
}

/* FUNCIONES MSJ */
void enviar_mensaje(char* mensaje, int socket_cliente, t_log * unLogger)
{
    t_paquete* paquete = crear_paquete();
    agregar_a_paquete(paquete, mensaje, strlen(mensaje) + 1);
    enviar_paquete(paquete, socket_cliente, unLogger);
    eliminar_paquete(paquete);
    log_info(unLogger, "Mensaje enviado: %s", mensaje);
}

char* recibir_mensaje(int socket_cliente, t_log * unLogger)
{
    int size;
    recv(socket_cliente, &size, sizeof(int), MSG_WAITALL);
    char* buffer = malloc(size);
    recv(socket_cliente, buffer, size, MSG_WAITALL);
    log_info(unLogger, "Mensaje recibido: %s", buffer);
    return buffer;
}

/*  HANDSHAKE SERVIDOR
    respuestaEsperada: es la respuesta que esperarecibir del cliente. Por ejemplo, CPU enviara un 2 y Kernel esperara un 2 
    handshake: Es el codigo del handshake del modulo. Por ejemplo, Kernel = 1, CPU = 2, Memoria = 3, IO = 4
    fd_conexion = socket_cliente
*/
//recibirHandshake(1, 3, cliente_kernel); MEMORIA
void recibirHandshake(int respuestaEsperada, int handshake, int fd_conexion) //
{
    int respuesta = 0;

    recv(fd_conexion, &respuesta, sizeof(int),MSG_WAITALL);

    if (respuesta != respuestaEsperada) { // comparo lo recibido con lo esperado
        handshake = -1;
        send(fd_conexion,&handshake, sizeof(int), 0);
        close(fd_conexion);
        perror("Error en el Handshake \n");
        return;
    }
    send(fd_conexion,&handshake, sizeof(int), 0);
    printf("Hanshake finalizado \n");
}

/* HANDSHAKE CLIENTE */
//enviarHandshake(3, 1, socket_servidor);
void enviarHandshake(int respuestaEsperada, int handshake, int fd_conexion)
{
    send(fd_conexion, &handshake, sizeof(int), 0);
    int respuesta = 0;
    recv(fd_conexion, &respuesta, sizeof(int),MSG_WAITALL);
    if (respuesta != respuestaEsperada) {
        perror("Error en el Handshake \n");
        return;
    }
    printf("Hanshake finalizado \n");
}

t_paquete* recibir_paquete(int unSocket, t_log * unLogger, int bloqueo)
{
    t_paquete* valoresSerializados = malloc(sizeof(t_paquete));
    valoresSerializados->buffer = malloc(sizeof(t_buffer));
        
    // Recibimos el codigo de operacion
    int bytesRecibidos = 0;
    if(bloqueo) bytesRecibidos = recv(unSocket, &(valoresSerializados->codigo_operacion), sizeof(int), MSG_WAITALL);
    if(!bloqueo) bytesRecibidos = recv(unSocket, &(valoresSerializados->codigo_operacion), sizeof(int), MSG_DONTWAIT);

    if (bytesRecibidos <= 0 && bloqueo)
    {
        // El otro lado cerró la conexión o hubo un error
        log_info(unLogger,"La conexión fue cerrada por kernel o hubo un error.");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    if (bytesRecibidos <= 0 && !bloqueo)
    {
        // El otro lado cerró la conexión o hubo un error
        log_info(unLogger,"No llego interrupcion con el pid asociado");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    // Recibir el tamaño del buffer
    if (recv(unSocket, &(valoresSerializados->buffer->size), sizeof(uint32_t), MSG_WAITALL) <= 0) {
        log_error(unLogger, "Error al recibir tamaño del buffer size");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    valoresSerializados->buffer->stream = malloc(valoresSerializados->buffer->size);

    if (recv(unSocket, valoresSerializados->buffer->stream, valoresSerializados->buffer->size, MSG_WAITALL) <= 0) {
        log_error(unLogger, "Error al recibir el contenido del buffer stream");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    return valoresSerializados;
}

void enviarBuffer(t_buffer* buffer, int instruccion, int unSocket)
{
    // Creo Paquete para enviar
    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = instruccion;
    paquete->buffer = buffer;
    uint32_t desplazamiento = 0;

    // Crear el stream final para enviar el socket
    void* streamAEnviar = malloc(buffer->size + sizeof(int) + sizeof(uint32_t));
    desplazamiento = 0;
    memcpy (streamAEnviar + desplazamiento, &(paquete->codigo_operacion), sizeof(int)); // op code
    desplazamiento += sizeof(int);
    memcpy (streamAEnviar + desplazamiento, &(paquete->buffer->size), sizeof(uint32_t)); //size
    desplazamiento += sizeof(uint32_t);
    memcpy (streamAEnviar + desplazamiento, paquete->buffer->stream, paquete->buffer->size); // buffer

    send(unSocket, streamAEnviar, (sizeof(int) + paquete->buffer->size + sizeof(uint32_t)), 0);

    free(streamAEnviar);

    eliminar_paquete(paquete);

}