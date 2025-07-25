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
TIEMPO_SUSPENSION=120000
LOG_LEVEL=INFO
EOF
    # Memoria.config
    cat > ${MEMORIA_CONFIG_FILE} <<EOF
PUERTO_ESCUCHA=${PUERTO_MEMORIA}
TAM_MEMORIA=4096
TAM_PAGINA=64
ENTRADAS_POR_TABLA=4
CANTIDAD_NIVELES=2
RETARDO_MEMORIA=500
RETARDO_SWAP=15000
PATH_INSTRUCCIONES=${PATH_INSTRUCCIONES}
LOG_LEVEL=INFO
DUMP_PATH=${PATH_DUMP}
PATH_SWAPFILE=${PATH_SWAPFILE}
EOF
    # CPU1.config & CPU2.config
    for i in 1 2; do
      cat > ../cpu/cpu${i}.config <<EOF
IP_MEMORIA=${IP_SHARED}
PUERTO_MEMORIA=${PUERTO_MEMORIA}
IP_KERNEL=${IP_SHARED}
PUERTO_KERNEL_DISPATCH=${PUERTO_KERNEL_DISPATCH}
PUERTO_KERNEL_INTERRUPT=${PUERTO_KERNEL_INTERRUPT}
ENTRADAS_TLB=4
REEMPLAZO_TLB=LRU
ENTRADAS_CACHE=2
REEMPLAZO_CACHE=CLOCK
RETARDO_CACHE=250
LOG_LEVEL=INFO
EOF
    done
    # IO.config
    cat > ${IO_CONFIG_FILE} <<EOF
IP_KERNEL=${IP_SHARED}
PUERTO_KERNEL=${PUERTO_KERNEL_IO}
LOG_LEVEL=INFO
EOF
}

echo "======================================================="
echo "=== INICIANDO PRUEBA: PLANIFICACIÓN CORTO PLAZO ==="
echo "======================================================="
generate_configs

${COMPILAR} && sleep 1

# --- Parte 1: FIFO ---
echo -e "\n[PASO 1/3] Ejecutando con FIFO y 2 CPUs."
sed -i 's/ALGORITMO_CORTO_PLAZO=.*/ALGORITMO_CORTO_PLAZO=FIFO/' ${KERNEL_CONFIG_FILE}
(cd ${MEMORIA_PATH} && ${MEMORIA_BIN} &) && sleep 1
(cd ${KERNEL_PATH} && ${KERNEL_BIN} "PLANI_CORTO_PLAZO" 0 &) && sleep 1
(cd ${CPU_PATH} && ${CPU_BIN} 1 &) && sleep 1
(cd ${CPU_PATH} && ${CPU_BIN} 2 &) && sleep 1
(cd ${IO_PATH} && ${IO_BIN} "DISCO" &)
echo -e "\n[ACCIÓN] Sistema iniciado. Levanta un 2do IO 'DISCO' en otra terminal y luego mátalos."
read -p "Presiona Enter para continuar con SJF..."
./kill_all.sh && sleep 2

# --- Parte 2: SJF ---
echo -e "\n[PASO 2/3] Ejecutando con SJF y 1 CPU."
sed -i 's/ALGORITMO_CORTO_PLAZO=.*/ALGORITMO_CORTO_PLAZO=SJF/' ${KERNEL_CONFIG_FILE}
(cd ${MEMORIA_PATH} && ${MEMORIA_BIN} &) && sleep 1
(cd ${KERNEL_PATH} && ${KERNEL_BIN} "PLANI_CORTO_PLAZO" 0 &) && sleep 1
(cd ${CPU_PATH} && ${CPU_BIN} 1 &) && sleep 1
(cd ${IO_PATH} && ${IO_BIN} "DISCO" &)
echo -e "\n[ACCIÓN] Sistema iniciado. Espera a los procesos infinitos y mata la IO."
read -p "Presiona Enter para continuar con SRT..."
./kill_all.sh && sleep 2

# --- Parte 3: SRT ---
echo -e "\n[PASO 3/3] Ejecutando con SRT y 1 CPU."
sed -i 's/ALGORITMO_CORTO_PLAZO=.*/ALGORITMO_CORTO_PLAZO=SRT/' ${KERNEL_CONFIG_FILE}
(cd ${MEMORIA_PATH} && ${MEMORIA_BIN} &) && sleep 1
(cd ${KERNEL_PATH} && ${KERNEL_BIN} "PLANI_CORTO_PLAZO" 0 &) && sleep 1
(cd ${CPU_PATH} && ${CPU_BIN} 1 &) && sleep 1
(cd ${IO_PATH} && ${IO_BIN} "DISCO" &)
echo -e "\n[ACCIÓN] Sistema iniciado. Espera a los procesos infinitos y mata la IO."
read -p "Presiona Enter para finalizar la prueba..."
