#!/bin/bash
source ./shared_config.sh
trap './kill_all.sh' EXIT

generate_configs() {
    # Kernel.config
    cat > ${KERNEL_CONFIG_FILE} <<EOF
IP_MEMORIA=${IP_SHARED}
PUERTO_MEMORIA=${PUERTO_MEMORIA}
PUERTO_ESCUCHA_DISPATCH=${PUERTO_KERNEL_DISPATCH}
PUERTO_ESCUCHA_INTERRUPT=${PUERTO_KERNEL_INTERRUPT}
PUERTO_ESCUCHA_IO=${PUERTO_KERNEL_IO}
ALGORITMO_CORTO_PLAZO=FIFO
ALGORITMO_INGRESO_A_READY=FIFO
ALFA=1
ESTIMACION_INICIAL=10000
TIEMPO_SUSPENSION=3000
LOG_LEVEL=INFO
EOF
    # Memoria.config
    cat > ${MEMORIA_CONFIG_FILE} <<EOF
PUERTO_ESCUCHA=${PUERTO_MEMORIA}
TAM_MEMORIA=2048
TAM_PAGINA=32
ENTRADAS_POR_TABLA=4
CANTIDAD_NIVELES=3
RETARDO_MEMORIA=500
RETARDO_SWAP=5000
PATH_INSTRUCCIONES=${PATH_INSTRUCCIONES}
LOG_LEVEL=INFO
DUMP_PATH=${PATH_DUMP}
PATH_SWAPFILE=${PATH_SWAPFILE}
EOF
    # CPU1.config
    cat > ../cpu/cpu1.config <<EOF
IP_MEMORIA=${IP_SHARED}
PUERTO_MEMORIA=${PUERTO_MEMORIA}
IP_KERNEL=${IP_SHARED}
PUERTO_KERNEL_DISPATCH=${PUERTO_KERNEL_DISPATCH}
PUERTO_KERNEL_INTERRUPT=${PUERTO_KERNEL_INTERRUPT}
ENTRADAS_TLB=0
REEMPLAZO_TLB=FIFO
ENTRADAS_CACHE=2
REEMPLAZO_CACHE=CLOCK
RETARDO_CACHE=250
LOG_LEVEL=INFO
EOF
    # IO.config
    cat > ${IO_CONFIG_FILE} <<EOF
IP_KERNEL=${IP_SHARED}
PUERTO_KERNEL=${PUERTO_KERNEL_IO}
LOG_LEVEL=INFO
EOF
}

echo "======================================================="
echo "========= INICIANDO PRUEBA: MEMORIA - CACHÉ =========="
echo "======================================================="
generate_configs

${COMPILAR} && sleep 1

# --- Parte 1: CLOCK ---
echo -e "\n[PASO 1/2] Ejecutando con algoritmo de caché CLOCK."
sed -i 's/REEMPLAZO_CACHE=.*/REEMPLAZO_CACHE=CLOCK/' ../cpu/cpu1.config
(cd ${MEMORIA_PATH} && ${MEMORIA_BIN} &) && sleep 1
(cd ${KERNEL_PATH} && ${KERNEL_BIN} "MEMORIA_BASE" "256" &) && sleep 1
(cd ${CPU_PATH} && ${CPU_BIN} 1 &) && sleep 1
(cd ${IO_PATH} && ${IO_BIN} "DISCO" &) && sleep 1
echo -e "\n[ACCIÓN] Sistema iniciado. Esperar a que el proceso finalice."
read -p "Presiona Enter para continuar con CLOCK-M..."
./kill_all.sh && sleep 2

# --- Parte 2: CLOCK-M ---
echo -e "\n[PASO 2/2] Ejecutando con algoritmo de caché CLOCK-M."
sed -i 's/REEMPLAZO_CACHE=.*/REEMPLAZO_CACHE=CLOCK-M/' ../cpu/cpu1.config
(cd ${MEMORIA_PATH} && ${MEMORIA_BIN} &) && sleep 1
(cd ${KERNEL_PATH} && ${KERNEL_BIN} "MEMORIA_BASE" "256" &) && sleep 1
(cd ${CPU_PATH} && ${CPU_BIN} 1 &) && sleep 1
(cd ${IO_PATH} && ${IO_BIN} "DISCO" &) && sleep 1
echo -e "\n[ACCIÓN] Sistema iniciado. Esperar a que el proceso finalice."
read -p "Presiona Enter para finalizar la prueba..."
