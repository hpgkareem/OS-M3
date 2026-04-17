#include <iostream>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <openssl/evp.h>
#include <string>

using namespace std;

#define PORT 8080
#define BUFFER_SIZE 4096
#define AES_KEY "01234567890123456789012345678901"
#define AES_IV  "0123456789012345"

int aes_encrypt(char *message, int msg_len, char *encrypted_data) {
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int len1 = 0, len2 = 0;
    EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, (unsigned char*)AES_KEY, (unsigned char*)AES_IV);
    EVP_EncryptUpdate(ctx, (unsigned char*)encrypted_data, &len1, (unsigned char*)message, msg_len);
    EVP_EncryptFinal_ex(ctx, (unsigned char*)encrypted_data + len1, &len2);
    EVP_CIPHER_CTX_free(ctx);
    return len1 + len2;
}

int aes_decrypt(char *encrypted_data, int enc_len, char *decrypted_message) {
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int len1 = 0, len2 = 0;
    EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, (unsigned char*)AES_KEY, (unsigned char*)AES_IV);
    EVP_DecryptUpdate(ctx, (unsigned char*)decrypted_message, &len1, (unsigned char*)encrypted_data, enc_len);
    EVP_DecryptFinal_ex(ctx, (unsigned char*)decrypted_message + len1, &len2);
    EVP_CIPHER_CTX_free(ctx);
    return len1 + len2;
}

int main() {
    int sock;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE], text[BUFFER_SIZE];
    sock = socket(AF_INET, SOCK_STREAM, 0);
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);
    if (connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) return -1;

    string user, pass;
    cout << "Username: "; getline(cin, user);
    cout << "Password: "; getline(cin, pass);
    string creds = user + " " + pass;
    send(sock, creds.c_str(), creds.length(), 0);

    int auth = read(sock, buffer, BUFFER_SIZE);
    buffer[auth] = '\0';
    if (strcmp(buffer, "GRANTED") != 0) { cout << "Denied"; return 0; }

    cout << "Logged in. Commands: LIST, READ, COPY, WRITE, DELETE, UPLOAD, DOWNLOAD, EXIT" << endl;
    while (true) {
        string input;
        cout << "> "; getline(cin, input);
        if (input.empty()) continue;
        int enc_len = aes_encrypt((char*)input.c_str(), input.length(), buffer);
        send(sock, buffer, enc_len, 0);
        if (input == "EXIT") break;
        int valread = read(sock, buffer, BUFFER_SIZE);
        int dec_len = aes_decrypt(buffer, valread, text);
        text[dec_len] = '\0';
        cout << text << endl;
    }
    close(sock);
    return 0;
}
