#include <utils/utilsIO.h>

int main(int argc, char* argv[]) {
    //nombre = argv[1];
    nombre = "DISCO";
    iniciar_parametros_globales();
    iniciar_conexion_kernel();
    
    // Hilo que recibe continuamente los pedidos de IO del kernel
    pthread_t hilo_io;
    pthread_create(&hilo_io, NULL, ciclo_peticion_kernel, NULL);
    pthread_join(hilo_io, NULL);

    terminar_programa();
    return EXIT_SUCCESS;
}

void* ciclo_peticion_kernel(void* arg) {
    while (peticion_kernel());  // Para que finalice correctamente
    return NULL;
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
	pthread_create(&hilo_kernel, NULL, canal_kernel, NULL);
    pthread_join(hilo_kernel, NULL);
}

void* canal_kernel(void* arg)
{
    fd_conexion_server_kernel = crear_conexion(ip_kernel, puerto_kernel, logger_io, "KERNEL");
    recibirHandshake(1, 4, fd_conexion_server_kernel);
    enviar_mensaje(nombre, fd_conexion_server_kernel, logger_io);
    return NULL;
}

bool peticion_kernel()
{
    int cod_op, pid, sleeping_time;

    ssize_t res = recv(fd_conexion_server_kernel, &cod_op, sizeof(int), MSG_WAITALL);
    if (res == 0) {
        log_warning(logger_io, "El kernel cerró la conexión (socket cerrado).");
        return false;
    } else if (res < 0) {
        log_error(logger_io, "Error al recibir cod_op del kernel");
        return false;
    }
    log_info(logger_io, "Código de operación recibido: %d", cod_op);

    if (recv(fd_conexion_server_kernel, &pid, sizeof(int), MSG_WAITALL) <= 0) {
        log_error(logger_io, "Error al recibir PID del kernel.");
        return false;
    }
    log_info(logger_io, "PID recibido: %d", pid);

    if (recv(fd_conexion_server_kernel, &sleeping_time, sizeof(int), MSG_WAITALL) <= 0) {
        log_error(logger_io, "Error al recibir tiempo de espera del kernel.");
        return false;
    }
    log_info(logger_io, "Tiempo de espera recibido: %d ms", sleeping_time);

    log_info(logger_obligatorio_io, "## PID: %d - Inicio de IO - Tiempo: %d", pid, sleeping_time);

    usleep(sleeping_time*1000);

    send(fd_conexion_server_kernel, &pid, sizeof(int), 0);

    log_info(logger_obligatorio_io, "## PID: %d - Fin de IO.", pid);

    return true;
}

void terminar_programa()
{
    liberar_conexion(fd_conexion_server_kernel, logger_io);
    log_destroy(logger_io);
    log_destroy(logger_obligatorio_io);
	config_destroy(config_io);
}