#ifndef UTILS_H_
#define UTILS_H_

#include<stdio.h>
#include<stdlib.h>
#include<signal.h>
#include<unistd.h>
#include<sys/socket.h>
#include<netdb.h>
#include<string.h>
#include<commons/log.h>
#include<commons/config.h>
#include <pthread.h>
#include <commons/string.h>
#include <commons/collections/dictionary.h>
typedef enum
{
	MENSAJE,
	PAQUETE
}op_code;

typedef struct
{
	int size;
	void* stream;
} t_buffer;

typedef struct
{
	int codigo_operacion;
	t_buffer* buffer;
} t_paquete;

/* NOTA: Agrego las variables t_log * unLogger, char * conectado
para que se pueda usar el logger que tiene adentro la funcion
el logger que tenia antes funciona para el TP0 pero vamos a 
generalizar para que lo usemos todos */

/* Funciones Socket */
int crear_conexion(char* ip, char* puerto, t_log * unLogger, char * conectado);
int iniciar_servidor(char* ip, char* puerto, t_log * unLogger, char * conectado);
int esperar_cliente(int socket_servidor, t_log * unLogger);
void liberar_conexion(int socket_cliente, t_log * unLogger);

/* Funciones Paquete */
t_paquete* crear_paquete(void);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void* serializar_paquete(t_paquete* paquete, int bytes);
void enviar_paquete(t_paquete* paquete, int socket_cliente, t_log * unLogger);
void eliminar_paquete(t_paquete* paquete);
void enviarBuffer(t_buffer* buffer, int instruccion, int unSocket);

/* Funciones MSJ*/
void enviar_mensaje(char* mensaje, int socket_cliente, t_log * unLogger);
char* recibir_mensaje(int socket_cliente, t_log * unLogger);

/* HANDSHAKE SERVIDOR */
void recibirHandshake(int respuestaEsperada, int handshake, int fd_conexion);
t_paquete* recibir_paquete(int unSocket, t_log * unLogger, int bloqueo);

/* HANDSHAKE CLIENTE */
void enviarHandshake(int respuestaEsperada, int handshake, int fd_conexion);


#endif /* UTILS_H_ */