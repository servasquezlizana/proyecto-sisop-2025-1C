#!/bin/bash
echo "[INFO] Compilando el proyecto completo..."
make -C ../utils
make -C ../memoria
make -C ../kernel
make -C ../cpu
make -C ../io
echo "[INFO] Compilación finalizada."
