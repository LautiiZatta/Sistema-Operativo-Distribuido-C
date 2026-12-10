#ifndef STORAGE_CONSOLA_H_
#define STORAGE_CONSOLA_H_

/*
 * Consola local por stdin. Comandos: INFO, LS, CAT <nombre> <cantBytes>,
 * WRITE <nombre> <hexa>, RM <nombre>. Bloquea hasta EOF (Ctrl+D).
 */
void consola_ejecutar(void);

#endif /* STORAGE_CONSOLA_H_ */
