#!/bin/bash
source ./shared_config.sh
trap './kill_all.sh' EXIT

generate_configs() {
    # ... (la función generate_configs es la misma que ya tenías, no la pego para abreviar) ...
    # ... asegúrate de que esté aquí ...
}

echo "======================================================="
echo "=== INICIANDO PRUEBA: PLANIFICACIÓN CORTO PLAZO ==="
echo "======================================================="
generate_configs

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
