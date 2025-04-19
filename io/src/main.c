#include <utils/utilsIO.h>

int main(int argc, char* argv[]) {
    int * sleep_time;
    iniciar_parametros_globales();
    iniciar_conexion_kernel();
    //hacerHandshake(argv[1], sleep_time);
    //usleep(sleep_time);
    terminar_programa();
    return EXIT_SUCCESS;
}

void iniciar_parametros_globales()
{
    config_io = config_create("./io.config");
    logger_io = log_create("io_logs.log", "io", 1, LOG_LEVEL_INFO);
    logger_obligatorio_io = log_create("io_log_obligatorio.log", "io", 1, LOG_LEVEL_INFO);
    ip_kernel = config_get_string_value(config_io,"IP_KERNEL");
    puerto_kernel = config_get_string_value(config_io,"PUERTO_KERNEL");
    log_level = config_get_string_value(config_io,"LOG_LEVEL");
}

void iniciar_conexion_kernel()
{
    pthread_t hilo_kernel;

	pthread_create(&hilo_kernel, NULL, (void*)canal_kernel, NULL);

    pthread_join(hilo_kernel, NULL);
}

void canal_kernel()
{
    fd_conexion_server_kernel = crear_conexion(ip_kernel, puerto_kernel, logger_io, "KERNEL");
    enviarHandshakeIO(1, fd_conexion_server_kernel);
}

void enviarHandshake_IO(char * nombre, int fd_conexion)
{
    t_buffer* buffer = malloc(sizeof(t_buffer));
    uint32_t desplazamiento = 0;
    
    int long_nombre = strlen(nombre);
    int handshake = 4;

    /*Cargo el buffer*/
    buffer->size = sizeof(uint32_t) + long_nombre;
    buffer->stream = malloc(buffer->size);
    memcpy(buffer->stream + desplazamiento, &long_nombre, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);
    memcpy(buffer->stream + desplazamiento, nombre, strlen(cmdLine));    

    // Creo Paquete para enviar con el hs correspondiente
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = handshake;
    paquete->buffer = buffer;

    // Crear el stream final para enviar el socket
    void* streamAEnviar = malloc(buffer->size + sizeof(int) + sizeof(uint32_t));
    desplazamiento = 0;
    memcpy (streamAEnviar + desplazamiento, &(paquete->codigo_operacion), sizeof(int)); // hs
    desplazamiento += sizeof(int);
    memcpy (streamAEnviar + desplazamiento, &(paquete->buffer->size), sizeof(uint32_t)); //size
    desplazamiento += sizeof(uint32_t);
    memcpy (streamAEnviar + desplazamiento, paquete->buffer->stream, paquete->buffer->size); // buffer

    send(fd_conexion, streamAEnviar, (sizeof(int) + paquete->buffer->size + sizeof(uint32_t)), 0);
    
    int bytesRecibidos = recv(unSocket, &(valoresSerializados->codigo_operacion), sizeof(int), MSG_WAITALL);

    free(nombre);
    free(streamAEnviar);
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
}

void recibirHandshake_IO(int respuestaEsperada, int unSocket, int * sleep_time)
{   
    t_paquete* valoresSerializados = malloc(sizeof(t_paquete));
    valoresSerializados->buffer = malloc(sizeof(t_buffer));
        
    // Primero recibimos el codigo de operacion
    int bytesRecibidos = recv(unSocket, &(valoresSerializados->codigo_operacion), sizeof(int), MSG_WAITALL);
    if (bytesRecibidos <= 0)
    {
        // El otro lado cerró la conexión o hubo un error
        log_info(logger_cpu,"La conexión fue cerrada por memoria o hubo un error.");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    if (recv(unSocket, &(valoresSerializados->buffer->size), sizeof(uint32_t), MSG_WAITALL) <= 0) {
        log_error(logger_cpu, "Error al recibir tamaño del buffer size Memoria");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    valoresSerializados->buffer->stream = malloc(valoresSerializados->buffer->size);

    if (recv(unSocket, valoresSerializados->buffer->stream, valoresSerializados->buffer->size, MSG_WAITALL) <= 0) {
        log_error(logger_cpu, "Error al recibir el contenido del buffer stream Memoria");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    void* valores = NULL;
    void* streamAux = valoresSerializados->buffer->stream;

    int respuesta = 0;
    respuesta = valoresSerializados->codigo_operacion;
    if (respuesta != respuestaEsperada) {
        free(valoresSerializados->buffer->stream);
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        perror("Error en el Handshake \n");
        return;
    }

    memcpy(&sleep_time, streamAux, sizeof(int));
    streamAux += sizeof(int);

    printf("Hanshake finalizado y nombre recibido\n");

    free(valoresSerializados->buffer->stream);
    free(valoresSerializados->buffer);
    free(valoresSerializados);

}

void hacerHandshake(char * nombre, int * sleep_time)
{
    fd_conexion_client_kernel = crear_conexion(ip_kernel, puerto_kernel, logger_io, "CANAL KERNEL");
    enviarHandshake_IO(nombre, fd_conexion_client_kernel);
    recibirHanshake_IO(1, fd_conexion_client_kernel, sleep_time);
}

void enviarHandshakeIO(int respuestaEsperada, int fd_conexion)
{
    int handshake = 4;
    send(fd_conexion, &handshake, sizeof(int), 0);
    int respuesta = 0;
    recv(fd_conexion, &respuesta, sizeof(int),MSG_WAITALL);
    if (respuesta != respuestaEsperada) {
        perror("Error en el Handshake \n");
        return;
    }
    printf("Hanshake finalizado \n");
}

void terminar_programa()
{    
    log_destroy(logger_io);
    log_destroy(logger_obligatorio_io);
	config_destroy(config_io);
    liberar_conexion(fd_conexion_client_kernel);
}