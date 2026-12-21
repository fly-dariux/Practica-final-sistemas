/*
 * simul_ext.c
 * Simulador de un sistema de ficheros tipo ext muy simplificado.
 * Trabaja sobre el fichero binario "particion.bin" (100 bloques de 512 bytes).
 *
 * Disposicion de la particion:
 *   bloque 0 : superbloque      bloque 1 : bytemaps (bloques e inodos)
 *   bloque 2 : lista de inodos  bloque 3 : directorio
 *   bloques 4..99 : datos
 *
 * Idea clave: directorio (nombre -> inodo) -> inodo (tamaño + bloques) -> datos.
 * Comandos: info, bytemaps, dir, rename, imprimir, remove, copy, salir
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

/* Bloque de particion.bin en el que esta cada estructura */
#define BLQ_SUPERBLOQUE 0
#define BLQ_BYTEMAPS    1
#define BLQ_INODOS      2
#define BLQ_DIRECTORIO  3

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);

int main()
{
    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];
    int grabardatos = 0;
    FILE *fent;

    /* Lectura del fichero completo de una sola vez, con control de errores */
    fent = fopen("particion.bin", "r+b");
    if (fent == NULL) {
        printf("ERROR: no se puede abrir particion.bin\n");
        return 1;
    }
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        printf("ERROR: particion.bin esta incompleto\n");
        fclose(fent);
        return 1;
    }

    /* Cada estructura se copia desde su bloque. El directorio (20 entradas
       de 20 bytes = 400 bytes) no llena un bloque: se copia sizeof(directorio). */
    memcpy(&ext_superblock, &datosfich[BLQ_SUPERBLOQUE], sizeof(ext_superblock));
    memcpy(&ext_bytemaps,   &datosfich[BLQ_BYTEMAPS],    sizeof(ext_bytemaps));
    memcpy(&ext_blq_inodos, &datosfich[BLQ_INODOS],      sizeof(ext_blq_inodos));
    memcpy(directorio,      &datosfich[BLQ_DIRECTORIO],  sizeof(directorio));
    memcpy(memdatos,        &datosfich[PRIM_BLOQUE_DATOS], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    /* Bucle de tratamiento de comandos */
    for (;;) {
        do {
            printf(">> ");
            fflush(stdout);
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL)
                strcpy(comando, "salir");      /* fin de entrada (Ctrl+D) */
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        /* Comandos de solo lectura: no hace falta escribir en disco */
        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
            continue;
        }

        /* Comandos que modifican la particion */
        if (strcmp(orden, "rename") == 0)
            Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2);
        if (strcmp(orden, "remove") == 0)
            Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                   argumento1, fent);
        if (strcmp(orden, "copy") == 0) {
            Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                   memdatos, argumento1, argumento2, fent);
            grabardatos = 1;                   /* copy cambia bloques de datos */
        }

        /* Escritura de metadatos (tambien con "salir") */
        Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
        GrabarByteMaps(&ext_bytemaps, fent);
        GrabarSuperBloque(&ext_superblock, fent);
        if (grabardatos)
            GrabarDatos(memdatos, fent);
        grabardatos = 0;

        /* Con "salir" ya estan los metadatos: faltan los datos y cerrar */
        if (strcmp(orden, "salir") == 0) {
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        }
    }
}

/* Separa la linea en orden + argumentos. Devuelve 0 si el comando es valido
   y tiene los argumentos que necesita; si no, muestra el error y devuelve 1. */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    int n, i;

    orden[0] = argumento1[0] = argumento2[0] = '\0';
    n = sscanf(strcomando, "%99s %99s %99s", orden, argumento1, argumento2);
    if (n <= 0)                       /* linea vacia */
        return 1;

    /* La orden no distingue mayusculas ("Copy"); los nombres de fichero SI */
    for (i = 0; orden[i]; i++)
        orden[i] = (char)tolower((unsigned char)orden[i]);

    if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
        strcmp(orden, "dir") == 0 || strcmp(orden, "salir") == 0)
        return 0;
    if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0) {
        if (n >= 2)
            return 0;
        printf("ERROR: Uso: %s <fichero>\n", orden);
        return 1;
    }
    if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0) {
        if (n >= 3)
            return 0;
        printf("ERROR: Uso: %s <origen> <destino>\n", orden);
        return 1;
    }
    printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
    return 1;
}

void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    printf("Bloque %u Bytes\n", psup->s_block_size);
    printf("inodos particion = %u\n", psup->s_inodes_count);
    printf("inodos libres = %u\n", psup->s_free_inodes_count);
    printf("Bloques particion = %u\n", psup->s_blocks_count);
    printf("Bloques libres = %u\n", psup->s_free_blocks_count);
    printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    int i;

    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++)
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    printf("\nBloques [0-24] :");
    for (i = 0; i < 25; i++)
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    printf("\n");
}

/* Devuelve la posicion del fichero en el directorio, o -1 si no existe.
   Se salta la entrada 0 ("."). Una entrada esta vacia si su inodo es 0xFFFF
   (el nombre de una entrada vacia puede contener basura). */
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    int i;
    (void)inodos;
    for (i = 1; i < MAX_FICHEROS; i++)
        if (directorio[i].dir_inodo != NULL_INODO &&
            strcmp(directorio[i].dir_nfich, nombre) == 0)
            return i;
    return -1;
}

void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i, j;
    EXT_SIMPLE_INODE *ino;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO)
            continue;
        ino = &inodos->blq_inodos[directorio[i].dir_inodo];
        printf("%-16s tamaño:%u\tinodo:%u bloques:", directorio[i].dir_nfich,
               ino->size_fichero, directorio[i].dir_inodo);
        for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
            if (ino->i_nbloque[j] != NULL_BLOQUE)
                printf(" %u", ino->i_nbloque[j]);
        printf("\n");
    }
}

/* rename: solo cambia el nombre en la entrada del directorio */
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo)
{
    int pos = BuscaFich(directorio, inodos, nombreantiguo);

    if (pos < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombreantiguo);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombrenuevo) >= 0) {
        printf("ERROR: El fichero %s ya existe\n", nombrenuevo);
        return -1;
    }
    if (strlen(nombrenuevo) >= LEN_NFICH) {
        printf("ERROR: Nombre demasiado largo (maximo %d caracteres)\n", LEN_NFICH - 1);
        return -1;
    }
    strcpy(directorio[pos].dir_nfich, nombrenuevo);
    return 0;
}

/* imprimir: concatena los bloques del fichero en orden y los muestra */
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    int pos = BuscaFich(directorio, inodos, nombre);
    EXT_SIMPLE_INODE *ino;
    char texto[MAX_NUMS_BLOQUE_INODO * SIZE_BLOQUE + 1];
    int j;

    if (pos < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    ino = &inodos->blq_inodos[directorio[pos].dir_inodo];

    /* Cada bloque va a continuacion del anterior, en el orden del inodo */
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO && ino->i_nbloque[j] != NULL_BLOQUE; j++)
        memcpy(texto + j * SIZE_BLOQUE,
               memdatos[ino->i_nbloque[j] - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);

    texto[ino->size_fichero] = '\0';   /* el resto del ultimo bloque es relleno */
    puts(texto);
    return 0;
}

/* remove: libera bloques, inodo y entrada. No borra el contenido de los bloques */
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich)
{
    int pos = BuscaFich(directorio, inodos, nombre);
    unsigned short ninodo;
    EXT_SIMPLE_INODE *ino;
    int j;
    (void)fich;

    if (pos < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    ninodo = directorio[pos].dir_inodo;
    ino = &inodos->blq_inodos[ninodo];

    /* Bloques: libres en el bytemap y punteros a 0xFFFF */
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        if (ino->i_nbloque[j] != NULL_BLOQUE) {
            ext_bytemaps->bmap_bloques[ino->i_nbloque[j]] = 0;
            ext_superblock->s_free_blocks_count++;
        }
        ino->i_nbloque[j] = NULL_BLOQUE;
    }

    /* Inodo: tamaño 0 y libre en el bytemap */
    ino->size_fichero = 0;
    ext_bytemaps->bmap_inodos[ninodo] = 0;
    ext_superblock->s_free_inodes_count++;

    /* Entrada de directorio: nombre vacio e inodo 0xFFFF */
    directorio[pos].dir_nfich[0] = '\0';
    directorio[pos].dir_inodo = NULL_INODO;
    return 0;
}

/* copy: nuevo inodo + nuevos bloques (copiando los datos) + nueva entrada */
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich)
{
    int pos = BuscaFich(directorio, inodos, nombreorigen);
    int entrada = -1, ninodo = -1, nbloques = 0, bloque, i, j;
    EXT_SIMPLE_INODE *orig, *dest;
    (void)fich;

    if (pos < 0) {
        printf("ERROR: Fichero %s no encontrado\n", nombreorigen);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombredestino) >= 0) {
        printf("ERROR: El fichero %s ya existe\n", nombredestino);
        return -1;
    }
    if (strlen(nombredestino) >= LEN_NFICH) {
        printf("ERROR: Nombre demasiado largo (maximo %d caracteres)\n", LEN_NFICH - 1);
        return -1;
    }
    orig = &inodos->blq_inodos[directorio[pos].dir_inodo];

    /* Primera entrada libre del directorio y primer inodo libre */
    for (i = 1; i < MAX_FICHEROS && entrada < 0; i++)
        if (directorio[i].dir_inodo == NULL_INODO)
            entrada = i;
    for (i = 0; i < MAX_INODOS && ninodo < 0; i++)
        if (ext_bytemaps->bmap_inodos[i] == 0)
            ninodo = i;
    while (nbloques < MAX_NUMS_BLOQUE_INODO && orig->i_nbloque[nbloques] != NULL_BLOQUE)
        nbloques++;
    if (entrada < 0 || ninodo < 0 || ext_superblock->s_free_blocks_count < (unsigned)nbloques) {
        printf("ERROR: No hay espacio suficiente para copiar\n");
        return -1;
    }

    /* Inodo nuevo: mismo tamaño, ocupado en el bytemap */
    dest = &inodos->blq_inodos[ninodo];
    dest->size_fichero = orig->size_fichero;
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
        dest->i_nbloque[j] = NULL_BLOQUE;
    ext_bytemaps->bmap_inodos[ninodo] = 1;
    ext_superblock->s_free_inodes_count--;

    /* Por cada bloque del origen: primer bloque libre, copiar datos y marcarlo */
    for (j = 0; j < nbloques; j++) {
        bloque = PRIM_BLOQUE_DATOS;
        while (ext_bytemaps->bmap_bloques[bloque] == 1)
            bloque++;
        memcpy(memdatos[bloque - PRIM_BLOQUE_DATOS].dato,
               memdatos[orig->i_nbloque[j] - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
        dest->i_nbloque[j] = (unsigned short)bloque;
        ext_bytemaps->bmap_bloques[bloque] = 1;
        ext_superblock->s_free_blocks_count--;
    }

    /* Entrada de directorio con el nombre nuevo y el inodo nuevo */
    strcpy(directorio[entrada].dir_nfich, nombredestino);
    directorio[entrada].dir_inodo = (unsigned short)ninodo;
    return 0;
}

/* Escribe un bloque completo en la posicion nbloque de particion.bin */
static void GrabarBloque(FILE *fich, int nbloque, const void *buf)
{
    fseek(fich, (long)nbloque * SIZE_BLOQUE, SEEK_SET);
    fwrite(buf, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich)
{
    unsigned char bloque[SIZE_BLOQUE] = {0};   /* el directorio no llena el bloque */

    GrabarBloque(fich, BLQ_INODOS, inodos);
    memcpy(bloque, directorio, MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR));
    GrabarBloque(fich, BLQ_DIRECTORIO, bloque);
}

void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    GrabarBloque(fich, BLQ_BYTEMAPS, ext_bytemaps);
}

void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    GrabarBloque(fich, BLQ_SUPERBLOQUE, ext_superblock);
}

void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    fseek(fich, (long)PRIM_BLOQUE_DATOS * SIZE_BLOQUE, SEEK_SET);
    fwrite(memdatos, SIZE_BLOQUE, MAX_BLOQUES_DATOS, fich);
    fflush(fich);
}
