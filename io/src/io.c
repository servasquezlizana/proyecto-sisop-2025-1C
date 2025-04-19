#include <utils/utilsIO.h>

int main(int argc, char* argv[]) {
    //int * sleep_time;
    iniciar_parametros_globales();
    iniciar_conexion_kernel();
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
}

void terminar_programa()
{
    liberar_conexion(fd_conexion_server_kernel, logger_io);
    log_destroy(logger_io);
    log_destroy(logger_obligatorio_io);
	config_destroy(config_io);
}