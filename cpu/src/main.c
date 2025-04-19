#include <utils/utilsCPU.h>
#include <utils/utils.h>

int main(int argc, char* argv[]) {
    iniciar_parametros_globales();
    iniciar_conexion_modulos();
    terminar_programa();
    return EXIT_SUCCESS;
}

void iniciar_parametros_globales()
{
    config_cpu = config_create("./cpu.config");

    logger_cpu = log_create("cpu_logs.log", "cpu", 1, LOG_LEVEL_INFO);
    logger_obligatorio_cpu = log_create("cpu_log_obligatorio.log", "cpu", 1, LOG_LEVEL_INFO);

    ip_memoria = config_get_string_value(config_cpu,"IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_cpu,"PUERTO_MEMORIA");

    ip_kernel = config_get_string_value(config_cpu,"IP_KERNEL");
    puerto_escucha_dispatch = config_get_string_value(config_cpu,"PUERTO_KERNEL_DISPATCH");
    puerto_escucha_interrupt = config_get_string_value(config_cpu,"PUERTO_KERNEL_INTERRUPT");
    
    entradas_tlb = config_get_string_value(config_cpu,"ENTRADAS_TLB");
    reemplazo_tlb = config_get_string_value(config_cpu,"REEMPLAZO_TLB");

    entradas_cache = config_get_string_value(config_cpu,"ENTRADAS_CACHE");
    reemplazo_cache = config_get_string_value(config_cpu,"REEMPLAZO_CACHE");
    retardo_cache = config_get_string_value(config_cpu,"RETARDO_CACHE");
   
    log_level = config_get_string_value(config_cpu,"LOG_LEVEL");

}

void iniciar_conexion_modulos()
{
    //pthread_t hilo_dispatch, hilo_interrupt, hilo_memoria;
    pthread_t hilo_dispatch, hilo_interrupt;


	pthread_create(&hilo_dispatch, NULL, (void*)canal_dispatch, NULL);
    pthread_create(&hilo_interrupt, NULL, (void*)canal_interrupt, NULL);
	//pthread_create(&hilo_memoria, NULL, (void*)canal_memoria, NULL);
	
    pthread_join(hilo_interrupt, NULL);
    pthread_join(hilo_dispatch, NULL);
    //pthread_join(hilo_memoria, NULL);
}

void canal_dispatch()
{
    fd_conexion_server_dispatch = crear_conexion(ip_kernel, puerto_escucha_dispatch, logger_cpu, "CANAL DISPATCH");
    enviarHandshake_CPU(1, fd_conexion_server_dispatch);
}

void canal_interrupt()
{
    fd_conexion_server_interrupt = crear_conexion(ip_kernel, puerto_escucha_interrupt, logger_cpu, "CANAL INTERRUPT");
    enviarHandshake_CPU(5, fd_conexion_server_interrupt);
}

void canal_memoria()
{   
    fd_conexion_server_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_cpu, "CANAL MEMORIA");
    enviarHandshake_CPU(3, fd_conexion_server_memoria);
}

void enviarHandshake_CPU(int respuestaEsperada, int fd_conexion)
{
    int handshake = 2;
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
    log_destroy(logger_cpu);
    log_destroy(logger_obligatorio_cpu);
	config_destroy(config_cpu);
    liberar_conexion(fd_conexion_client_memoria);
}