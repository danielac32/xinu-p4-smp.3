/* xsh_https.c - prueba del cliente HTTPS sobre wolfSSL + TCP Xinu */
#include <stdio.h>
#include <string.h>
#include <shell.h>
#include <tls_client.h>

shellcmd xsh_https(int nargs, char *args[])
{
    static char resp[2048];

    if (nargs != 3)
    {
        printf("Uso: https <host> <path>\n");
        return SHELL_ERROR;
    }
    if (xinu_https_get(args[1], args[2], resp, (int)sizeof(resp)) != OK)
    {
        fprintf(stderr, "https: fallo %s%s\n", args[1], args[2]);
        return SHELL_ERROR;
    }
    printf("%s\n", resp);
    return SHELL_OK;
}
