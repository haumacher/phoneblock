// Adding a caller to an existing Fritz!Box contact (#918) through the real
// web server and TR-064 client, against a fake Fritz!Box on 127.0.0.2:49000:
// the search over the downloaded phone book, and what is written back. The
// fake answers like a FRITZ!Box 7490 (challenge first, entry escaped once, a
// session ID in the download URL). Names and numbers are fictitious.

#define _GNU_SOURCE   // strcasestr

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "api.h"
#include "cJSON.h"
#include "config.h"
#include "linux_test_util.h"
#include "platform.h"
#include "stats.h"
#include "strbuf.h"
#include "web.h"

#define BOX "127.0.0.2"

// --- fake Fritz!Box ---------------------------------------------------------

static char s_book[65536];           // answer of /phonebook.lua
static char s_entry[16384];          // <NewPhonebookEntryData> of GetPhonebookEntryUID
static int  s_get_error;             // UPnPError of GetPhonebookEntryUID, 0: none
static int  s_set_error;             // … of SetPhonebookEntryUID
static char s_written[32768];        // the last body of an accepted SetPhonebookEntryUID
static int  s_writes;                // authenticated SetPhonebookEntryUID calls
static char s_book_id[8];            // <NewPhonebookID> of the last call
static const char *s_first_book = "Telefonbuch";  // name of phone book 0
static const char *s_reject;         // the action whose login the box rejects, NULL: none

static void answer(int client, const char *status, const char *body)
{
    static char message[70000];
    int n = snprintf(message, sizeof(message),
        "HTTP/1.1 %s\r\nContent-Type: text/xml\r\nContent-Length: %zu\r\n"
        "Connection: close\r\n\r\n%s", status, strlen(body), body);
    REQUIRE(n > 0 && (size_t)n < sizeof(message));
    for (int sent = 0; sent < n;) {
        ssize_t w = send(client, message + sent, (size_t)(n - sent), MSG_NOSIGNAL);
        if (w <= 0) break;
        sent += (int)w;
    }
}

static void soap_answer(int client, const char *action, const char *args)
{
    static char body[32768];
    int n = snprintf(body, sizeof(body),
        "<?xml version=\"1.0\"?>\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\">"
        "<s:Body>\n<u:%sResponse xmlns:u=\"urn:dslforum-org:service:X_AVM-DE_OnTel:1\">\n%s"
        "</u:%sResponse>\n</s:Body>\n</s:Envelope>", action, args, action);
    REQUIRE(n > 0 && (size_t)n < sizeof(body));
    answer(client, "200 OK", body);
}

static void soap_error(int client, int code)
{
    char body[512];
    snprintf(body, sizeof(body),
        "<s:Envelope><s:Body><s:Fault><faultcode>s:Client</faultcode>"
        "<faultstring>UPnPError</faultstring><detail><UPnPError><errorCode>%d</errorCode>"
        "<errorDescription>SpecifiedArrayIndexInvalid</errorDescription></UPnPError></detail>"
        "</s:Fault></s:Body></s:Envelope>", code);
    answer(client, "500 Internal Server Error", body);
}

static void soap_call(int client, const char *message, const char *body)
{
    if (strstr(body, "InitChallenge")) {
        answer(client, "503 Service Unavailable",
               "<s:Envelope><s:Header><h:Challenge><Status>Unauthenticated</Status>"
               "<Nonce>ABCDEF</Nonce><Realm>F!Box SOAP-Auth</Realm></h:Challenge></s:Header>"
               "<s:Body></s:Body></s:Envelope>");
        return;
    }
    // A FRITZ!Box answers a wrong user or password with HTTP 200.
    char rejected[64];
    snprintf(rejected, sizeof(rejected), "#%s\r\n", s_reject ? s_reject : "");
    if (s_reject && strcasestr(message, rejected)) {
        answer(client, "200 OK",
               "<s:Envelope><s:Header><h:Challenge><Status>Unauthenticated</Status>"
               "<Nonce>FEDCBA</Nonce><Realm>F!Box SOAP-Auth</Realm></h:Challenge></s:Header>"
               "<s:Body><s:Fault><faultcode>s:Client</faultcode><faultstring>UPnPError</faultstring>"
               "<detail><UPnPError><errorCode>503</errorCode><errorDescription>Auth. failed"
               "</errorDescription></UPnPError></detail></s:Fault></s:Body></s:Envelope>");
        return;
    }
    // The envelope arrived whole, whatever its size.
    REQUIRE(strstr(body, "</s:Envelope>") != NULL);
    const char *id = strstr(body, "<NewPhonebookID>");
    if (id) sscanf(id, "<NewPhonebookID>%7[0-9]", s_book_id);

    static char args[17000];
    if (strcasestr(message, "#GetPhonebookEntryUID\r\n")) {
        REQUIRE(strstr(body, "<NewPhonebookEntryUniqueID>42</NewPhonebookEntryUniqueID>") != NULL);
        if (s_get_error) { soap_error(client, s_get_error); return; }
        snprintf(args, sizeof(args),
                 "<NewPhonebookEntryData>%s</NewPhonebookEntryData>\n", s_entry);
        soap_answer(client, "GetPhonebookEntryUID", args);
    } else if (strcasestr(message, "#SetPhonebookEntryUID\r\n")) {
        s_writes++;
        if (s_set_error) { soap_error(client, s_set_error); return; }
        const char *from = strstr(body, "<NewPhonebookEntryData>");
        const char *to = strstr(body, "</NewPhonebookEntryData>");
        REQUIRE(from && to);
        snprintf(s_written, sizeof(s_written), "%.*s",
                 (int)(to - from - 23), from + 23);
        soap_answer(client, "SetPhonebookEntryUID",
                    "<NewPhonebookEntryUniqueID>42</NewPhonebookEntryUniqueID>\n");
    } else if (strcasestr(message, "#GetPhonebookList\r\n")) {
        soap_answer(client, "GetPhonebookList", "<NewPhonebookList>0,1</NewPhonebookList>");
    } else if (strcasestr(message, "#GetNumberOfEntries\r\n")) {
        soap_answer(client, "GetNumberOfEntries",
                    "<NewOnTelNumberOfEntries>0</NewOnTelNumberOfEntries>");
    } else if (strcasestr(message, "#GetPhonebook\r\n")) {
        snprintf(args, sizeof(args),
                 "<NewPhonebookName>%s</NewPhonebookName>\n<NewPhonebookExtraID></NewPhonebookExtraID>\n"
                 "<NewPhonebookURL>http://" BOX ":49000/phonebook.lua?sid=0123456789abcdef&amp;pbid=%s"
                 "</NewPhonebookURL>\n", strcmp(s_book_id, "0") == 0 ? s_first_book : "Telefonbuch",
                 s_book_id);
        soap_answer(client, "GetPhonebook", args);
    } else {
        fprintf(stderr, "unexpected call: %.300s\n", message);
        REQUIRE(false);
    }
}

static int s_listen_fd;

static void *box(void *unused)
{
    (void)unused;
    static char message[65536];
    for (;;) {
        int client = accept(s_listen_fd, NULL, NULL);
        if (client < 0) return NULL;
        size_t got = 0;
        const char *body = NULL;
        for (;;) {
            ssize_t n = recv(client, message + got, sizeof(message) - 1 - got, 0);
            if (n <= 0) break;
            got += (size_t)n;
            message[got] = '\0';
            const char *end = strstr(message, "\r\n\r\n");
            const char *length = strcasestr(message, "Content-Length: ");
            if (end && got >= (size_t)(end + 4 - message)
                              + (length ? (size_t)atoi(length + 16) : 0)) {
                body = end + 4;
                break;
            }
        }
        if (body && strncmp(message, "GET /phonebook.lua?sid=0123456789abcdef&pbid=", 45) == 0) {
            answer(client, "200 OK", s_book);
        } else if (body) {
            soap_call(client, message, body);
        }
        close(client);
    }
}

static void start_box(void)
{
    s_listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    int on = 1;
    setsockopt(s_listen_fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    struct sockaddr_in address = { .sin_family = AF_INET, .sin_port = htons(49000) };
    REQUIRE(inet_pton(AF_INET, BOX, &address.sin_addr) == 1);
    REQUIRE(bind(s_listen_fd, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(listen(s_listen_fd, 8) == 0);
    pthread_t thread;
    REQUIRE(pthread_create(&thread, NULL, box, NULL) == 0);
}

// --- client -----------------------------------------------------------------

static uint16_t s_port;

// One request; `code` gets the HTTP status. The parsed body (caller deletes).
static cJSON *call(const char *method, const char *uri, const char *form, int *code)
{
    static char response[65536];
    char message[1024];
    int length = snprintf(message, sizeof(message),
        "%s %s HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n"
        "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: %zu\r\n\r\n%s",
        method, uri, strlen(form), form);
    REQUIRE(length > 0 && (size_t)length < sizeof(message));
    int client = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = htons(s_port),
    };
    REQUIRE(connect(client, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(send(client, message, (size_t)length, MSG_NOSIGNAL) == length);
    size_t got = 0;
    ssize_t n;
    while (got + 1 < sizeof(response)
           && (n = recv(client, response + got, sizeof(response) - got - 1, 0)) > 0) {
        got += (size_t)n;
    }
    response[got] = '\0';
    close(client);
    REQUIRE(sscanf(response, "HTTP/1.%*d %d", code) == 1);
    const char *body = strstr(response, "\r\n\r\n");
    REQUIRE(body != NULL);
    cJSON *root = cJSON_Parse(body + 4);
    REQUIRE(root != NULL);
    return root;
}

static const char *text(const cJSON *root, const char *key)
{
    const cJSON *item = cJSON_GetObjectItem(root, key);
    return cJSON_IsString(item) ? item->valuestring : "(none)";
}

// The request fails with this status and code.
static void refused(const char *method, const char *uri, const char *form,
                    int status, const char *reason)
{
    int code;
    cJSON *root = call(method, uri, form, &code);
    if (code != status || strcmp(text(root, "code"), reason) != 0) {
        fprintf(stderr, "%s %s %s: %d %s, want %d %s\n", method, uri, form, code,
                text(root, "code"), status, reason);
        REQUIRE(false);
    }
    REQUIRE(cJSON_IsFalse(cJSON_GetObjectItem(root, "ok")));
    cJSON_Delete(root);
}

static void make_book(int janes, bool complete)
{
    strbuf_t sb = sb_init(s_book, sizeof(s_book));
    sb_appendf(&sb, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<phonebooks>\n<phonebook>\n");
    for (int i = 0; i < 300; i++) {
        sb_appendf(&sb, "<contact>\n<category>0</category>\n<person>\n<realName>%s %d</realName>\n"
                        "</person>\n<uniqueid>%d</uniqueid>\n</contact>\n",
                   i < janes ? "Jäne &amp; Co" : "Max", i, i + 40);
    }
    if (complete) sb_appendf(&sb, "</phonebook></phonebooks>\n");
    REQUIRE(!sb.truncated);
}

static void test_search(void)
{
    make_book(3, true);
    int code;
    cJSON *root = call("GET", "/api/phonebook/search?q=J%C3%84NE+%26", "", &code);
    REQUIRE(code == 200 && cJSON_IsTrue(cJSON_GetObjectItem(root, "ok")));
    REQUIRE(cJSON_IsFalse(cJSON_GetObjectItem(root, "more")));
    const cJSON *contacts = cJSON_GetObjectItem(root, "contacts");
    REQUIRE(cJSON_GetArraySize(contacts) == 3);
    REQUIRE(strcmp(text(cJSON_GetArrayItem(contacts, 2), "uid"), "42") == 0);
    REQUIRE(strcmp(text(cJSON_GetArrayItem(contacts, 2), "name"), "Jäne & Co 2") == 0);
    cJSON_Delete(root);
    REQUIRE(strcmp(s_book_id, "0") == 0);

    // The book picked in the dialog; nothing is stored by a search.
    root = call("GET", "/api/phonebook/search?q=none&phonebook_id=1", "", &code);
    REQUIRE(code == 200 && cJSON_GetArraySize(cJSON_GetObjectItem(root, "contacts")) == 0);
    cJSON_Delete(root);
    REQUIRE(strcmp(s_book_id, "1") == 0);
    REQUIRE(strcmp(config_fritzbox_phonebook(), "0") == 0);

    make_book(11, true);
    root = call("GET", "/api/phonebook/search?q=j", "", &code);
    REQUIRE(code == 200 && cJSON_GetArraySize(cJSON_GetObjectItem(root, "contacts")) == 10);
    REQUIRE(cJSON_IsTrue(cJSON_GetObjectItem(root, "more")));
    cJSON_Delete(root);

    refused("GET", "/api/phonebook/search", "", 400, "invalid_query");
    refused("GET", "/api/phonebook/search?q=+%20", "", 400, "invalid_query");
    refused("GET", "/api/phonebook/search?q=aaaaaaaaaabbbbbbbbbbccccccccccddddddddddeeeeeeeeee",
            "", 400, "invalid_query");
    // A book cut short is no answer: a contact may be missing.
    make_book(3, false);
    refused("GET", "/api/phonebook/search?q=j", "", 502, "tr064");
}

#define ENTRY_HEAD "&lt;?xml version=&quot;1.0&quot; encoding=&quot;utf-8&quot;?&gt;&lt;contact&gt;" \
    "&lt;category&gt;1&lt;/category&gt;&lt;person&gt;&lt;realName&gt;Jäne &amp;amp; Co&lt;/realName&gt;" \
    "&lt;imageURL&gt;/download.lua?path=/fonpix/1.jpg&lt;/imageURL&gt;&lt;/person&gt;&lt;telephony\n" \
    "nid=&quot;1&quot;&gt;&lt;number type=&quot;home&quot; prio=&quot;1&quot; id=&quot;0&quot;&gt;" \
    "0421 555-1&lt;/number&gt;"
#define ENTRY_TAIL "&lt;/telephony&gt;&lt;services&gt;&lt;email id=&quot;0&quot;&gt;%s&lt;/email&gt;" \
    "&lt;/services&gt;&lt;setup&gt;&lt;ringTone\nprefix=&quot;0&quot;&gt;17&lt;/ringTone&gt;&lt;/setup&gt;" \
    "&lt;uniqueid&gt;42&lt;/uniqueid&gt;&lt;/contact&gt;"
#define ADD "/api/phonebook/add"

// An entry whose e-mail address is `mail_len` characters long.
static void make_entry(char *out, size_t cap, const char *numbers, size_t mail_len)
{
    static char mail[16384];
    memset(mail, 'x', mail_len);
    mail[mail_len] = '\0';
    int n = snprintf(out, cap, ENTRY_HEAD "%s" ENTRY_TAIL, numbers, mail);
    REQUIRE(n > 0 && (size_t)n < cap);
}

static void test_add(void)
{
    static char want[16384];
    static const char added[] = "&lt;number type=&quot;mobile&quot; prio=&quot;0&quot; id=&quot;1&quot;&gt;"
                                "+491715550&lt;/number&gt;";
    // A usual entry, and one far beyond the former 2 KB envelope.
    for (size_t mail = 20; mail <= 4020; mail += 4000) {
        make_entry(s_entry, sizeof(s_entry), "", mail);
        make_entry(want, sizeof(want), added, mail);
        strstr(want, "nid=&quot;1")[10] = '2';
        s_writes = 0;
        int code;
        cJSON *root = call("POST", ADD, "number=%2B491715550&type=mobile&uid=42&name=ignored", &code);
        REQUIRE(code == 200 && cJSON_IsTrue(cJSON_GetObjectItem(root, "ok")));
        REQUIRE(strcmp(text(root, "name"), "Jäne & Co") == 0);
        REQUIRE(strcmp(text(root, "uid"), "42") == 0);
        cJSON_Delete(root);
        REQUIRE(s_writes == 1);
        REQUIRE(strcmp(s_written, want) == 0);
        // The calls listed get the contact's name.
        root = call("GET", "/api/calls", "", &code);
        const cJSON *listed = cJSON_GetArrayItem(cJSON_GetObjectItem(root, "calls"), 0);
        REQUIRE(strcmp(text(listed, "display"), "Jäne & Co") == 0);
        cJSON_Delete(root);
    }

    // From here on nothing may be written.
    s_writes = 0;
    make_entry(s_entry, sizeof(s_entry), "", 20);
    refused("POST", ADD, "number=%2B494215551&uid=42", 409, "has_number");
    refused("POST", ADD, "number=%2B491715550&uid=", 400, "invalid_uid");
    refused("POST", ADD, "number=%2B491715550&uid=42x", 400, "invalid_uid");
    refused("POST", ADD, "number=%2B491715550&uid=1234567890123456", 400, "invalid_uid");
    refused("POST", ADD, "number=x&uid=42", 400, "invalid_number");
    refused("POST", ADD, "number=%2B491715550&type=car&uid=42", 400, "invalid_type");
    make_entry(s_entry, sizeof(s_entry), "", 6000);
    refused("POST", ADD, "number=%2B491715550&uid=42", 409, "contact_too_large");
    make_entry(s_entry, sizeof(s_entry), "", 20);
    memcpy(strstr(s_entry, "uniqueid&gt;42") + 12, "43", 2);
    refused("POST", ADD, "number=%2B491715550&uid=42", 502, "tr064");
    s_get_error = 713;
    refused("POST", ADD, "number=%2B491715550&uid=42", 409, "no_contact");
    s_get_error = 0;
    REQUIRE(s_writes == 0);

    // A synced phone book: the box refuses the write.
    make_entry(s_entry, sizeof(s_entry), "", 20);
    s_set_error = 713;
    refused("POST", ADD, "number=%2B491715550&uid=42", 409, "not_writable");
    s_set_error = 0;

    // The chosen book moved to another ID: found by its name, and stored.
    s_first_book = "Neu";
    int code;
    cJSON *root = call("POST", ADD, "number=%2B491715550&uid=42", &code);
    REQUIRE(code == 200 && strcmp(text(root, "phonebook_id"), "1") == 0);
    cJSON_Delete(root);
    REQUIRE(strcmp(s_book_id, "1") == 0);
    REQUIRE(strcmp(config_fritzbox_phonebook(), "1") == 0);
    REQUIRE(strcmp(config_fritzbox_phonebook_name(), "Telefonbuch") == 0);
}

// The box answers, but no longer accepts the dongle's login: "does not answer"
// would send the user looking for a network problem.
static void test_login_rejected(void)
{
    make_book(3, true);
    make_entry(s_entry, sizeof(s_entry), "", 20);
    s_writes = 0;
    // The first call of each request, the check of the stored phone book's name.
    s_reject = "GetPhonebook";
    refused("GET", "/api/phonebook/search?q=j", "", 502, "box_login");
    refused("POST", ADD, "number=%2B491715550&uid=42", 502, "box_login");
    refused("POST", ADD, "number=%2B491715550&name=Jane", 502, "box_login");
    // A later one, with a phone book picked in the dialog.
    refused("GET", "/api/phonebook/search?q=j&phonebook_id=1", "", 502, "box_login");
    s_reject = "GetPhonebookEntryUID";
    refused("POST", ADD, "number=%2B491715550&uid=42", 502, "box_login");
    s_reject = "GetPhonebookList";
    refused("GET", "/api/phonebooks", "", 502, "box_login");
    REQUIRE(s_writes == 0);
    s_reject = "SetPhonebookEntryUID";
    refused("POST", ADD, "number=%2B491715550&uid=42", 502, "box_login");
    refused("POST", ADD, "number=%2B491715550&name=Jane", 502, "box_login");
    REQUIRE(s_writes == 0);
    s_reject = NULL;
}

int main(void)
{
    char config_path[256], calls_dir[256], calls_path[300];
    use_temp_config(config_path, sizeof(config_path));
    stats_setup();
    use_temp_calls(calls_dir, sizeof(calls_dir), calls_path, sizeof(calls_path));
    config_load();
    config_update_t u = {
        .sip_host = BOX, .fritzbox_app_user = "app", .fritzbox_app_pass = "secret",
        .fritzbox_phonebook = "0", .fritzbox_phonebook_name = "Telefonbuch",
        .auth_enabled = "0",
    };
    REQUIRE(config_update(&u) == PB_KV_OK);
    start_box();
    web_configure_listener(0, "127.0.0.1");
    web_start();
    s_port = web_listening_port();
    REQUIRE(s_port != 0);
    stats_record_call("+491715550", "", "", VERDICT_LEGITIMATE);

    test_search();
    test_login_rejected();
    test_add();

    unlink(calls_path);
    rmdir(calls_dir);
    unlink(config_path);
    puts("test_web_phonebook_linux: all checks passed");
    return 0;
}
