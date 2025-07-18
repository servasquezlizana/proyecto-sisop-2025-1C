#include <utils/utilsIO.h>

int main(int argc, char* argv[]) {
    //nombre = argv[1];
    nombre = "DISCO";
    iniciar_parametros_globales();
    iniciar_conexion_kernel();
    while(1) peticion_kernel();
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
    enviarHandshake(1, 4, fd_conexion_server_kernel);
    enviar_mensaje(nombre, fd_conexion_server_kernel, logger_io);
    //enviar_mensaje("IO_PIOLA", fd_conexion_server_kernel, logger_io);

}

void peticion_kernel()
{
    t_paquete* valoresSerializados = malloc(sizeof(t_paquete));
    valoresSerializados->buffer = malloc(sizeof(t_buffer));

    recv(fd_conexion_server_kernel, &(valoresSerializados->codigo_operacion), sizeof(int), MSG_WAITALL);

    valoresSerializados->buffer->stream = malloc(valoresSerializados->buffer->size);

    recv(fd_conexion_server_kernel, &(valoresSerializados->buffer->size), sizeof(uint32_t), MSG_WAITALL);

    void* streamAux = valoresSerializados->buffer->stream;

    int pid = 0, sleeping_time = 0;
    memcpy(&pid, streamAux, sizeof(int));
    streamAux += sizeof(int);
    memcpy(&sleeping_time, streamAux, sizeof(int));
    log_info(logger_obligatorio_io, "## PID: %d - Inicio de IO - Tiempo: %d", pid, sleeping_time);

    usleep(sleeping_time);

    send(fd_conexion_server_kernel, &pid, sizeof(int), 0);

    log_info(logger_obligatorio_io, "## PID: %d - Fin de IO.", pid);

    free(valoresSerializados->buffer->stream);
    free(valoresSerializados->buffer);
    free(valoresSerializados);
}

void terminar_programa()
{
    liberar_conexion(fd_conexion_server_kernel, logger_io);
    log_destroy(logger_io);
    log_destroy(logger_obligatorio_io);
	config_destroy(config_io);
}