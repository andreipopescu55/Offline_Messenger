#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <errno.h>

extern int errno;

void afiseazaAjutor() {
    printf("\nComenzi disponibile:\n");
    printf("register <username> <password> - Creează un cont nou\n");
    printf("login <username> <password> - Autentificare în cont\n");
    printf("send <destinatar> <mesaj> - Trimite un mesaj către un utilizator\n");
    printf("receive - Primește mesajele necitite\n");
    printf("quit - Închide aplicația\n");
    printf("help - Afișează acest ajutor\n\n");
}

int main(int argc, char *argv[]) {
    int sd;
    struct sockaddr_in server;
    char buf[300];

    if (argc != 3) {
        printf("Sintaxă: %s <adresa_server> <port>\n", argv[0]);
        return -1;
    }

    sd = socket(AF_INET, SOCK_STREAM, 0);
    if (sd == -1) {
        perror("Eroare la socket().\n");
        return errno;
    }

    server.sin_family = AF_INET;
    server.sin_addr.s_addr = inet_addr(argv[1]);
    server.sin_port = htons(atoi(argv[2]));

    if (connect(sd, (struct sockaddr *)&server, sizeof(struct sockaddr)) == -1) {
        perror("[client]Eroare la connect().\n");
        return errno;
    }

    printf("Bun venit! Folosiți 'help' pentru lista de comenzi.\n");

    while (1) {
        char command[300];
        printf("\n>> ");
        fgets(command, sizeof(command), stdin);
        command[strcspn(command, "\n")] = 0;

        if (strcmp(command, "help") == 0) {
            afiseazaAjutor();
            continue;
        }

        if (write(sd, command, strlen(command) + 1) <= 0) {
            perror("[client]Eroare la write() spre server.\n");
            return errno;
        }

        memset(buf, 0, 300);
        if (read(sd, buf, sizeof(buf)) <= 0) {
            perror("[client]Eroare la read() de la server.\n");
            return errno;
        }

        
        if (strcmp(command, "receive") == 0) {
            printf("\n=== Mesaje primite ===\n%s\n===================\n", buf);
        } else {
            printf("Răspuns server: %s\n", buf);
        }

        if (strcmp(command, "quit") == 0) {
            break;
        }
    }

    close(sd);
    return 0;
}
