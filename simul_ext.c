#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_DATOS *memdatos, char *nombre);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock, char *nombre, FILE *fich);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock, EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich);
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
    int comando_valido;

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];
    FILE *fent;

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

    memcpy(&ext_superblock, &datosfich[0], sizeof(ext_superblock));
    memcpy(&ext_bytemaps, &datosfich[1], sizeof(ext_bytemaps));
    memcpy(&ext_blq_inodos, &datosfich[2], sizeof(ext_blq_inodos));
    memcpy(directorio, &datosfich[3], sizeof(directorio));
    memcpy(memdatos, &datosfich[PRIM_BLOQUE_DATOS], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    while (1) {
        comando_valido = 0;
        while (comando_valido == 0) {
            printf(">> ");
            fflush(stdout);
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL) {
                strcpy(comando, "salir");
            }
            if (ComprobarComando(comando, orden, argumento1, argumento2) == 0) {
                comando_valido = 1;
            }
        }

        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
        }
        else if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
        }
        else if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
        }
        else if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
        }
        else if (strcmp(orden, "rename") == 0) {
            Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2);
            Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
        }
        else if (strcmp(orden, "remove") == 0) {
            Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock, argumento1, fent);
            Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
            GrabarByteMaps(&ext_bytemaps, fent);
            GrabarSuperBloque(&ext_superblock, fent);
        }
        else if (strcmp(orden, "copy") == 0) {
            Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock, memdatos, argumento1, argumento2, fent);
            Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
            GrabarByteMaps(&ext_bytemaps, fent);
            GrabarSuperBloque(&ext_superblock, fent);
            GrabarDatos(memdatos, fent);
        }
        else if (strcmp(orden, "salir") == 0) {
            Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
            GrabarByteMaps(&ext_bytemaps, fent);
            GrabarSuperBloque(&ext_superblock, fent);
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        }
    }
}

int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    int n;
    int i;

    orden[0] = '\0';
    argumento1[0] = '\0';
    argumento2[0] = '\0';

    n = sscanf(strcomando, "%99s %99s %99s", orden, argumento1, argumento2);
    if (n <= 0) {
        return 1;
    }

    for (i = 0; orden[i] != '\0'; i++) {
        orden[i] = tolower(orden[i]);
    }

    if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
        strcmp(orden, "dir") == 0 || strcmp(orden, "salir") == 0) {
        return 0;
    }
    if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0) {
        if (n >= 2) {
            return 0;
        }
        printf("ERROR: Uso: %s <fichero>\n", orden);
        return 1;
    }
    if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0) {
        if (n >= 3) {
            return 0;
        }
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
    for (i = 0; i < MAX_INODOS; i++) {
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    }
    printf("\n");

    printf("Bloques [0-24] :");
    for (i = 0; i < 25; i++) {
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    }
    printf("\n");
}

int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    int i;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo != NULL_INODO) {
            if (strcmp(directorio[i].dir_nfich, nombre) == 0) {
                return i;
            }
        }
    }
    return -1;
}

void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i;
    int j;
    int numinodo;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo != NULL_INODO) {
            numinodo = directorio[i].dir_inodo;
            printf("%-16s tamaño:%u\tinodo:%d bloques:", directorio[i].dir_nfich,
                   inodos->blq_inodos[numinodo].size_fichero, numinodo);
            for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
                if (inodos->blq_inodos[numinodo].i_nbloque[j] != NULL_BLOQUE) {
                    printf(" %u", inodos->blq_inodos[numinodo].i_nbloque[j]);
                }
            }
            printf("\n");
        }
    }
}

int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombreantiguo, char *nombrenuevo)
{
    int pos;

    pos = BuscaFich(directorio, inodos, nombreantiguo);
    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombreantiguo);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombrenuevo) != -1) {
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

int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_DATOS *memdatos, char *nombre)
{
    int pos;
    int numinodo;
    int j;
    int numbloque;
    char texto[MAX_NUMS_BLOQUE_INODO * SIZE_BLOQUE + 1];

    pos = BuscaFich(directorio, inodos, nombre);
    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }

    numinodo = directorio[pos].dir_inodo;

    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        if (inodos->blq_inodos[numinodo].i_nbloque[j] != NULL_BLOQUE) {
            numbloque = inodos->blq_inodos[numinodo].i_nbloque[j];
            memcpy(&texto[j * SIZE_BLOQUE], memdatos[numbloque - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
        }
    }

    texto[inodos->blq_inodos[numinodo].size_fichero] = '\0';
    puts(texto);
    return 0;
}

int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock, char *nombre, FILE *fich)
{
    int pos;
    int numinodo;
    int j;
    int numbloque;

    pos = BuscaFich(directorio, inodos, nombre);
    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }

    numinodo = directorio[pos].dir_inodo;

    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        if (inodos->blq_inodos[numinodo].i_nbloque[j] != NULL_BLOQUE) {
            numbloque = inodos->blq_inodos[numinodo].i_nbloque[j];
            ext_bytemaps->bmap_bloques[numbloque] = 0;
            ext_superblock->s_free_blocks_count++;
            inodos->blq_inodos[numinodo].i_nbloque[j] = NULL_BLOQUE;
        }
    }

    inodos->blq_inodos[numinodo].size_fichero = 0;
    ext_bytemaps->bmap_inodos[numinodo] = 0;
    ext_superblock->s_free_inodes_count++;

    strcpy(directorio[pos].dir_nfich, "");
    directorio[pos].dir_inodo = NULL_INODO;
    return 0;
}

int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock, EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich)
{
    int pos;
    int inodo_origen;
    int inodo_nuevo = -1;
    int entrada_libre = -1;
    int bloque_libre;
    int num_bloques = 0;
    int i;
    int j;

    pos = BuscaFich(directorio, inodos, nombreorigen);
    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombreorigen);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombredestino) != -1) {
        printf("ERROR: El fichero %s ya existe\n", nombredestino);
        return -1;
    }
    if (strlen(nombredestino) >= LEN_NFICH) {
        printf("ERROR: Nombre demasiado largo (maximo %d caracteres)\n", LEN_NFICH - 1);
        return -1;
    }

    inodo_origen = directorio[pos].dir_inodo;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO && entrada_libre == -1) {
            entrada_libre = i;
        }
    }

    for (i = 0; i < MAX_INODOS; i++) {
        if (ext_bytemaps->bmap_inodos[i] == 0 && inodo_nuevo == -1) {
            inodo_nuevo = i;
        }
    }

    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        if (inodos->blq_inodos[inodo_origen].i_nbloque[j] != NULL_BLOQUE) {
            num_bloques++;
        }
    }

    if (entrada_libre == -1 || inodo_nuevo == -1 || ext_superblock->s_free_blocks_count < num_bloques) {
        printf("ERROR: No hay espacio suficiente para copiar\n");
        return -1;
    }

    inodos->blq_inodos[inodo_nuevo].size_fichero = inodos->blq_inodos[inodo_origen].size_fichero;
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        inodos->blq_inodos[inodo_nuevo].i_nbloque[j] = NULL_BLOQUE;
    }
    ext_bytemaps->bmap_inodos[inodo_nuevo] = 1;
    ext_superblock->s_free_inodes_count--;

    for (j = 0; j < num_bloques; j++) {
        bloque_libre = PRIM_BLOQUE_DATOS;
        while (ext_bytemaps->bmap_bloques[bloque_libre] == 1) {
            bloque_libre++;
        }

        memcpy(memdatos[bloque_libre - PRIM_BLOQUE_DATOS].dato,
               memdatos[inodos->blq_inodos[inodo_origen].i_nbloque[j] - PRIM_BLOQUE_DATOS].dato,
               SIZE_BLOQUE);

        inodos->blq_inodos[inodo_nuevo].i_nbloque[j] = bloque_libre;
        ext_bytemaps->bmap_bloques[bloque_libre] = 1;
        ext_superblock->s_free_blocks_count--;
    }

    strcpy(directorio[entrada_libre].dir_nfich, nombredestino);
    directorio[entrada_libre].dir_inodo = inodo_nuevo;
    return 0;
}

void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich)
{
    unsigned char bloque_dir[SIZE_BLOQUE];

    memset(bloque_dir, 0, SIZE_BLOQUE);
    memcpy(bloque_dir, directorio, MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR));

    fseek(fich, 2 * SIZE_BLOQUE, SEEK_SET);
    fwrite(inodos, SIZE_BLOQUE, 1, fich);

    fseek(fich, 3 * SIZE_BLOQUE, SEEK_SET);
    fwrite(bloque_dir, SIZE_BLOQUE, 1, fich);

    fflush(fich);
}

void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    fseek(fich, 1 * SIZE_BLOQUE, SEEK_SET);
    fwrite(ext_bytemaps, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    fseek(fich, 0, SEEK_SET);
    fwrite(ext_superblock, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    fseek(fich, PRIM_BLOQUE_DATOS * SIZE_BLOQUE, SEEK_SET);
    fwrite(memdatos, SIZE_BLOQUE, MAX_BLOQUES_DATOS, fich);
    fflush(fich);
}
