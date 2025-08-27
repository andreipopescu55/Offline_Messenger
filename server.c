
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <sqlite3.h>
#include <errno.h>

#define PORT 2908
#define MAX_CLIENTS 100

extern int errno;

typedef struct thData {
    int idThread;
    int clientSocket;
    char username[100];
    int loggedIn;
} thData;

sqlite3 *db;
sqlite3_stmt *stmt;

void *gestionareClient(void *arg);
void proceseazaComanda(thData *td, const char *comanda);
void trimiteRaspuns(int socket, const char *raspuns);
int creeazaBazaDeDate();
int inregistreazaUtilizator(const char *username, const char *parola);
int autentificaUtilizator(const char *username, const char *parola);
int salveazaMesaj(const char *expeditor, const char *destinatar, const char *mesaj);
char *recupereazaMesaje(const char *destinatar);

int main() {
    int serverSocket, clientSocket;
    struct sockaddr_in serverAddr, clientAddr;
    socklen_t clientAddrLen = sizeof(clientAddr);
    pthread_t fire[MAX_CLIENTS];
    int i = 0;

    if (creeazaBazaDeDate() != 0) {
        fprintf(stderr, "[Server] Eroare la inițializarea bazei de date.\n");
        return -1;
    }
    printf("[Server] Baza de date inițializată cu succes.\n");

    if ((serverSocket = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("[Server] Eroare la crearea socket-ului");
        return errno;
    }

    int reuse = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    bzero(&serverAddr, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    serverAddr.sin_port = htons(PORT);

    if (bind(serverSocket, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) == -1) {
        perror("[Server] Eroare la bind()");
        close(serverSocket);
        return errno;
    }

    if (listen(serverSocket, 5) == -1) {
        perror("[Server] Eroare la listen()");
        close(serverSocket);
        return errno;
    }
    printf("[Server] Serverul ascultă pe portul %d...\n", PORT);

    while (1) {
        clientSocket = accept(serverSocket, (struct sockaddr *)&clientAddr, &clientAddrLen);
        if (clientSocket < 0) {
            perror("[Server] Eroare la accept()");
            continue;
        }

        thData *td = (thData *)malloc(sizeof(thData));
        td->idThread = i++;
        td->clientSocket = clientSocket;
        td->loggedIn = 0;
        memset(td->username, 0, sizeof(td->username));

        pthread_create(&fire[i], NULL, &gestionareClient, td);
    }

    sqlite3_close(db);
    close(serverSocket);
    return 0;
}

void *gestionareClient(void *arg) {
    thData *td = (thData *)arg;
    char buffer[300];

    printf("[Thread %d] Așteaptă comenzi...\n", td->idThread);
    
    while (1) {
        memset(buffer, 0, 300);
        if (read(td->clientSocket, buffer, sizeof(buffer)) <= 0) {
            printf("[Thread %d] Clientul s-a deconectat.\n", td->idThread);
            break;
        }
        
        printf("[Thread %d] Mesaj primit: %s\n", td->idThread, buffer);
        proceseazaComanda(td, buffer);
        
        if (strcmp(buffer, "quit") == 0) break;
    }

    close(td->clientSocket);
    free(td);
    return NULL;
}

void proceseazaComanda(thData *td, const char *comanda) {
    char cmd[100], param1[100], param2[100], mesaj[200];
    char raspuns[300];

    if (sscanf(comanda, "%s", cmd) < 1) {
        trimiteRaspuns(td->clientSocket, "Comandă invalidă");
        return;
    }

    if (strcmp(cmd, "register") == 0) {
        if (sscanf(comanda, "%*s %s %s", param1, param2) == 2) {
            if (inregistreazaUtilizator(param1, param2) == 0) {
                trimiteRaspuns(td->clientSocket, "Înregistrare reușită");
            } else {
                trimiteRaspuns(td->clientSocket, "Eroare la înregistrare");
            }
        } else {
            trimiteRaspuns(td->clientSocket, "Syntax: register <username> <password>");
        }
    }
    else if (strcmp(cmd, "login") == 0) {
        if (sscanf(comanda, "%*s %s %s", param1, param2) == 2) {
            if (autentificaUtilizator(param1, param2)) {
                strcpy(td->username, param1);
                td->loggedIn = 1;
                
                // Recuperează mesajele necitite
                char *mesajeNecitite = recupereazaMesaje(param1);
                if (mesajeNecitite) {
                    sprintf(raspuns, "Autentificare reușită\n%s", mesajeNecitite);
                    free(mesajeNecitite);
                } else {
                    strcpy(raspuns, "Autentificare reușită. Nu aveți mesaje noi.");
                }
                trimiteRaspuns(td->clientSocket, raspuns);
            } else {
                trimiteRaspuns(td->clientSocket, "Autentificare eșuată");
            }
        } else {
            trimiteRaspuns(td->clientSocket, "Syntax: login <username> <password>");
        }
    }
    else if (strcmp(cmd, "send") == 0) {
        if (!td->loggedIn) {
            trimiteRaspuns(td->clientSocket, "Trebuie să fiți autentificat pentru a trimite mesaje");
            return;
        }
        
        char *p = strchr(comanda + 5, ' ');
        if (p && sscanf(comanda, "%*s %s %[^\n]", param1, mesaj) == 2) {
            if (salveazaMesaj(td->username, param1, mesaj) == 0) {
                trimiteRaspuns(td->clientSocket, "Mesaj trimis cu succes");
            } else {
                trimiteRaspuns(td->clientSocket, "Eroare la trimiterea mesajului");
            }
        } else {
            trimiteRaspuns(td->clientSocket, "Syntax: send <destinatar> <mesaj>");
        }
    }else if(strcmp(cmd, "receive")== 0)
    {
        if(!td->loggedIn){
            trimiteRaspuns(td->clientSocket, "Trebuie să fiți autentificat pentru a primi mesaje ");
        }
        char *mesaje= recupereazaMesaje(td->username);
        if(mesaje){
            printf("[Thread %d] Trimit mesaje pentru %s\n", td->idThread, td->username);
        trimiteRaspuns(td->clientSocket, mesaje);
        free(mesaje);
    } else {
        printf("[Thread %d] Nu există mesaje noi pentru %s\n", td->idThread, td->username);
        trimiteRaspuns(td->clientSocket, "Nu aveți mesaje noi");
    }
        }
    
    else if (strcmp(cmd, "quit") == 0) {
        trimiteRaspuns(td->clientSocket, "La revedere!");
    }
    else {
        trimiteRaspuns(td->clientSocket, "Comandă necunoscută");
    }

}
void trimiteRaspuns(int socket, const char *raspuns) {
    if (write(socket, raspuns, strlen(raspuns) + 1) <= 0) {
        printf("[Thread] Eroare la trimiterea răspunsului\n");
    }
}

int creeazaBazaDeDate() {
    int rc = sqlite3_open("messenger.db", &db);
    if (rc) {
        fprintf(stderr, "Eroare la deschiderea bazei de date: %s\n", sqlite3_errmsg(db));
        return rc;
    }

    const char *sql_users = "CREATE TABLE IF NOT EXISTS users ("
                           "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                           "username TEXT UNIQUE NOT NULL,"
                           "password TEXT NOT NULL);";

    const char *sql_messages = "CREATE TABLE IF NOT EXISTS messages ("
                              "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                              "sender TEXT NOT NULL,"
                              "receiver TEXT NOT NULL,"
                              "message TEXT NOT NULL,"
                              "delivered INTEGER DEFAULT 0);";

    rc = sqlite3_exec(db, sql_users, 0, 0, 0);
    if (rc != SQLITE_OK) return rc;

    rc = sqlite3_exec(db, sql_messages, 0, 0, 0);
    return rc;
}

int inregistreazaUtilizator(const char *username, const char *parola) {
    const char *sql = "INSERT INTO users (username, password) VALUES (?, ?);";
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, 0);
    if (rc != SQLITE_OK) return rc;

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, parola, -1, SQLITE_STATIC);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return (rc == SQLITE_DONE) ? 0 : 1;
}

int autentificaUtilizator(const char *username, const char *parola) {
    const char *sql = "SELECT 1 FROM users WHERE username = ? AND password = ?;";
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, 0);
    if (rc != SQLITE_OK) return 0;

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, parola, -1, SQLITE_STATIC);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return (rc == SQLITE_ROW) ? 1 : 0;
}

int salveazaMesaj(const char *expeditor, const char *destinatar, const char *mesaj) {
    const char *sql = "INSERT INTO messages (sender, receiver, message) VALUES (?, ?, ?);";
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, 0);
    if (rc != SQLITE_OK) return rc;

    sqlite3_bind_text(stmt, 1, expeditor, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, destinatar, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, mesaj, -1, SQLITE_STATIC);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return (rc == SQLITE_DONE) ? 0 : 1;
}

char *recupereazaMesaje(const char *destinatar) {
    const char *sql = "SELECT sender, message FROM messages WHERE receiver = ? AND delivered = 0;";
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, 0);
    if (rc != SQLITE_OK) return NULL;

    sqlite3_bind_text(stmt, 1, destinatar, -1, SQLITE_STATIC);

    char *mesaje = malloc(1024);
    if (!mesaje) return NULL;
    
    strcpy(mesaje, "Mesaje necitite:\n");
    int hasMessages = 0;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        hasMessages = 1;
        const char *sender = (const char *)sqlite3_column_text(stmt, 0);
        const char *message = (const char *)sqlite3_column_text(stmt, 1);
        
        char temp[512];
        sprintf(temp, "De la %s: %s\n", sender, message);
        strcat(mesaje, temp);
    }
    sqlite3_finalize(stmt);

    if (!hasMessages) {
        free(mesaje);
        return NULL;
    }

    // Marchează mesajele ca livrate
    const char *update_sql = "UPDATE messages SET delivered = 1 WHERE receiver = ? AND delivered = 0;";
    sqlite3_prepare_v2(db, update_sql, -1, &stmt, 0);
    sqlite3_bind_text(stmt, 1, destinatar, -1, SQLITE_STATIC);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return mesaje;
}