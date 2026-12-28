/* The C side of the online package: messages between computers over UDP, which games use because one lost packet does not
   hold up the next. Messages are cut into pieces; a piece is sent again until the other side says that it came, and the
   pieces are put back in order. Fast messages are sent once, and only the newest counts.

   A packet: "Kz", the version, its kind, the number of the connection (8 bytes), then what belongs to its kind. A new
   player must first send back a number that only arrives at its real address, so nobody can join with a false one. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET Socket;
#define NO_SOCKET INVALID_SOCKET
#define close_socket closesocket
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef int Socket;
#define NO_SOCKET (-1)
#define close_socket close
#endif

enum { HELLO = 1, PROVE, JOIN, WELCOME, PIECE, MORE, FAST, HEARD, BYE, FULL };
enum { PIECE_SIZE = 1100, PACKET_SIZE = 1200, WINDOW = 128, MOST_PLAYERS = 256, MOST_LINKS = 64 };
#define MOST_MESSAGE (1 << 20)             /* one message */
#define MOST_WAITING (8 << 20)             /* what waits for one player, or for the program */
#define SILENCE 10.0                       /* seconds without a sign until a player is gone */

typedef struct Piece {
    struct Piece *next;
    uint32_t number;
    int size, tries;
    bool is_more;
    double sent;
    uint8_t data[];
} Piece;

typedef struct {
    bool is_used, is_ready;                /* ready: both sides know each other */
    struct sockaddr_in address;
    uint64_t token;
    Piece *first, *last;                   /* not yet confirmed, in order */
    uint32_t next_out, next_in, fast_out, fast_in;
    size_t waiting;
    Piece *early[WINDOW];                  /* pieces that came before their turn */
    uint8_t *part;                         /* the message that is being put together */
    size_t part_size;
    bool owes_answer;
    double heard, spoke, delay, wobble;
} Player;

typedef struct Event {
    struct Event *next;
    int kind, from;                        /* 1 joined, 2 left, 3 message */
    size_t size;
    char words[];
} Event;

typedef struct {
    Socket socket;
    bool is_host;
    int most;
    uint64_t secret, own;                  /* the host's for proving, the player's number for its attempt */
    Player *players;                       /* 1.. on a host; a player has only the host, as 0 */
    Event *first, *last, *now;
    size_t waiting;
} Link;

static Link *links[MOST_LINKS];
static int test_loss;                      /* percent, for tests */
static uint32_t test_random = 12345;

static double now(void) {
#if defined(_WIN32)
    LARGE_INTEGER often, count;
    QueryPerformanceFrequency(&often);
    QueryPerformanceCounter(&count);
    return (double)count.QuadPart / (double)often.QuadPart;
#else
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return (double)time.tv_sec + (double)time.tv_nsec / 1e9;
#endif
}

/* A number that nobody can guess, from the system */
#if defined(_WIN32)
#define SystemFunction036 NTAPI SystemFunction036
#include <ntsecapi.h>
#undef SystemFunction036
#endif
static uint64_t secret_number(void) {
    uint64_t number = 0;
#if defined(_WIN32)
    if (!RtlGenRandom(&number, sizeof number)) number = 0;
#else
    FILE *file = fopen("/dev/urandom", "rb");
    if (file) {
        if (fread(&number, sizeof number, 1, file) != 1) number = 0;
        fclose(file);
    }
#endif
    return number;
}

static void put(uint8_t *place, uint64_t value, int bytes) {
    for (int i = 0; i < bytes; i++) place[i] = (uint8_t)(value >> (8 * i));
}

static uint64_t get(const uint8_t *place, int bytes) {
    uint64_t value = 0;
    for (int i = 0; i < bytes; i++) value |= (uint64_t)place[i] << (8 * i);
    return value;
}

/* SipHash-2-4 of an address and a number, with a secret: what a new player has to send back */
#define TURN(x, b) ((x) << (b) | (x) >> (64 - (b)))
static uint64_t proof(uint64_t secret, const struct sockaddr_in *address, uint64_t own) {
    uint64_t second = TURN(secret, 32) ^ 0x9e3779b97f4a7c15u;
    uint64_t a = secret ^ 0x736f6d6570736575u, b = second ^ 0x646f72616e646f6du, c = secret ^ 0x6c7967656e657261u, d = second ^ 0x7465646279746573u;
    uint64_t words[3] = {(uint64_t)address->sin_addr.s_addr << 16 | address->sin_port, own, (uint64_t)16 << 56};
#define ROUND a += b; b = TURN(b, 13) ^ a; a = TURN(a, 32); c += d; d = TURN(d, 16) ^ c; a += d; d = TURN(d, 21) ^ a; c += b; b = TURN(b, 17) ^ c; c = TURN(c, 32);
    for (int i = 0; i < 3; i++) {
        d ^= words[i];
        ROUND ROUND
        a ^= words[i];
    }
    c ^= 0xff;
    ROUND ROUND ROUND ROUND
    return a ^ b ^ c ^ d;
}

static void throw_out(Link *link, const struct sockaddr_in *to, const uint8_t *packet, int size) {
    if (test_loss) {
        /* For tests: some packets are lost, some come twice, and some come late */
        static struct { Socket socket; struct sockaddr_in to; int size; uint8_t data[PACKET_SIZE]; } late;
        test_random = test_random * 1103515245u + 12345u;
        int luck = (int)(test_random >> 16) % 100;
        if (luck < test_loss) return;
        if (luck > 90) sendto(link->socket, (const char *)packet, size, 0, (const struct sockaddr *)to, sizeof *to);
        else if (luck > 80 && !late.size) {
            late.socket = link->socket;
            late.to = *to;
            late.size = size;
            memcpy(late.data, packet, (size_t)size);
            return;
        } else if (late.size && luck > 60) {
            sendto(late.socket, (const char *)late.data, late.size, 0, (struct sockaddr *)&late.to, sizeof late.to);
            late.size = 0;
        }
    }
    sendto(link->socket, (const char *)packet, size, 0, (const struct sockaddr *)to, sizeof *to);
}

static int start_packet(uint8_t *packet, int kind, uint64_t token) {
    packet[0] = 'K';
    packet[1] = 'z';
    packet[2] = 1;
    packet[3] = (uint8_t)kind;
    put(packet + 4, token, 8);
    return 12;
}

static void send_simple(Link *link, const struct sockaddr_in *to, int kind, uint64_t token, uint64_t first, uint64_t second) {
    uint8_t packet[64] = {0};
    int size = start_packet(packet, kind, token);
    put(packet + size, first, 8);
    put(packet + size + 8, second, 8);
    throw_out(link, to, packet, size + 16);
}

static void send_piece(Link *link, Player *player, Piece *piece, double time) {
    uint8_t packet[PACKET_SIZE];
    int size = start_packet(packet, piece->is_more ? MORE : PIECE, player->token);
    put(packet + size, piece->number, 4);
    memcpy(packet + size + 4, piece->data, (size_t)piece->size);
    piece->sent = time;
    piece->tries++;
    player->spoke = time;
    throw_out(link, &player->address, packet, size + 4 + piece->size);
}

/* What came: everything before next_in, and a bit for each of the 64 after it */
static void send_heard(Link *link, Player *player, double time) {
    uint8_t packet[64];
    int size = start_packet(packet, HEARD, player->token);
    uint64_t bits = 0;
    for (uint32_t i = 0; i < 64; i++)
        if (player->early[(player->next_in + 1 + i) % WINDOW]) bits |= (uint64_t)1 << i;
    put(packet + size, player->next_in, 4);
    put(packet + size + 4, bits, 8);
    player->owes_answer = false;
    player->spoke = time;
    throw_out(link, &player->address, packet, size + 12);
}

static void add_event(Link *link, int kind, int from, const uint8_t *words, size_t size) {
    Event *event = malloc(sizeof *event + size + 1);
    if (!event) return;
    event->next = NULL;
    event->kind = kind;
    event->from = from;
    event->size = size;
    if (size) memcpy(event->words, words, size);
    event->words[size] = 0;
    if (link->last) link->last->next = event;
    else link->first = event;
    link->last = event;
    link->waiting += size + sizeof *event;
}

static void forget(Link *link, int number, bool tell) {
    Player *player = &link->players[number];
    if (!player->is_used) return;
    bool was_ready = player->is_ready;
    for (Piece *piece = player->first; piece;) {
        Piece *next = piece->next;
        free(piece);
        piece = next;
    }
    for (int i = 0; i < WINDOW; i++) free(player->early[i]);
    free(player->part);
    memset(player, 0, sizeof *player);
    if (tell && (was_ready || !link->is_host)) add_event(link, 2, number, NULL, 0);
}

/* Text of Kurz is always correct UTF-8, and what comes from outside may not be */
static bool is_text(const uint8_t *c, size_t size) {
    for (size_t i = 0; i < size;) {
        uint32_t code = c[i];
        size_t more = code < 0x80 ? 0 : code >= 0xc2 && code < 0xe0 ? 1 : code >= 0xe0 && code < 0xf0 ? 2 : code >= 0xf0 && code < 0xf5 ? 3 : 9;
        if (!code || more == 9 || i + more >= size + (more == 0)) return false;
        if (more) code &= 0x3fu >> more;
        for (size_t j = 1; j <= more; j++) {
            if ((c[i + j] & 0xc0) != 0x80) return false;
            code = code << 6 | (c[i + j] & 0x3f);
        }
        if ((more == 2 && (code < 0x800 || (code >= 0xd800 && code < 0xe000))) || (more == 3 && (code < 0x10000 || code > 0x10ffff))) return false;
        i += more + 1;
    }
    return true;
}

/* A piece whose turn it is. false if the other side breaks the rules */
static bool take_piece(Link *link, int number, const uint8_t *data, size_t size, bool is_more) {
    Player *player = &link->players[number];
    if (player->part_size + size > MOST_MESSAGE) return false;
    if (!player->part && !is_more) {
        if (!is_text(data, size)) return false;
        add_event(link, 3, number, data, size);
        return true;
    }
    uint8_t *part = realloc(player->part, player->part_size + size + 1);
    if (!part) return false;
    memcpy(part + player->part_size, data, size);
    player->part = part;
    player->part_size += size;
    if (is_more) return true;
    if (!is_text(part, player->part_size)) return false;
    add_event(link, 3, number, part, player->part_size);
    free(part);
    player->part = NULL;
    player->part_size = 0;
    return true;
}

static void came_piece(Link *link, int number, const uint8_t *data, int size, bool is_more) {
    Player *player = &link->players[number];
    uint32_t place = (uint32_t)get(data, 4), ahead = place - player->next_in;
    data += 4;
    size -= 4;
    player->owes_answer = true;
    if (ahead >= WINDOW || link->waiting > MOST_WAITING) return;       /* old, or the program reads too slowly */
    if (ahead) {
        Piece **early = &player->early[place % WINDOW];
        if (*early || ahead > 64) return;
        Piece *piece = malloc(sizeof *piece + (size_t)size);
        if (!piece) return;
        piece->size = size;
        piece->is_more = is_more;
        memcpy(piece->data, data, (size_t)size);
        *early = piece;
        return;
    }
    bool is_fine = take_piece(link, number, data, (size_t)size, is_more);
    player->next_in++;
    while (is_fine) {
        Piece **early = &player->early[player->next_in % WINDOW];
        if (!*early) break;
        is_fine = take_piece(link, number, (*early)->data, (size_t)(*early)->size, (*early)->is_more);
        free(*early);
        *early = NULL;
        player->next_in++;
    }
    if (!is_fine) {
        send_simple(link, &player->address, BYE, player->token, 0, 0);
        forget(link, number, true);
    }
}

static void came_heard(Player *player, uint32_t until, uint64_t bits, double time) {
    if (until - (player->first ? player->first->number : player->next_out) > player->next_out - (player->first ? player->first->number : player->next_out)) return;
    Piece **place = &player->first, *before = NULL;
    while (*place) {
        Piece *piece = *place;
        uint32_t after = piece->number - until;
        bool is_there = (int32_t)after < 0 || (after >= 1 && after <= 64 && (bits >> (after - 1) & 1));
        if (!is_there) {
            if (after > 64 && (int32_t)after > 0) break;
            before = piece;
            place = &piece->next;
            continue;
        }
        if (piece->tries == 1) {
            double took = time - piece->sent;
            if (player->delay == 0) {
                player->delay = took;
                player->wobble = took / 2;
            } else {
                double off = took > player->delay ? took - player->delay : player->delay - took;
                player->wobble += (off - player->wobble) / 4;
                player->delay += (took - player->delay) / 8;
            }
        }
        player->waiting -= (size_t)piece->size + sizeof *piece;
        *place = piece->next;
        if (player->last == piece) player->last = before;
        free(piece);
    }
}

static int find_player(Link *link, const struct sockaddr_in *from) {
    for (int i = link->is_host ? 1 : 0; i <= (link->is_host ? link->most : 0); i++) {
        Player *player = &link->players[i];
        if (player->is_used && player->address.sin_addr.s_addr == from->sin_addr.s_addr && player->address.sin_port == from->sin_port) return i;
    }
    return -1;
}

static void came(Link *link, const struct sockaddr_in *from, const uint8_t *packet, int size, double time) {
    if (size < 12 || packet[0] != 'K' || packet[1] != 'z' || packet[2] != 1) return;
    int kind = packet[3], number = find_player(link, from);
    uint64_t token = get(packet + 4, 8);
    const uint8_t *data = packet + 12;
    size -= 12;
    if (link->is_host && (kind == HELLO || kind == JOIN)) {
        if (size < 16) return;
        uint64_t own = get(data, 8), right = proof(link->secret, from, own);
        if (kind == HELLO) {
            send_simple(link, from, PROVE, own, right, 0);
            return;
        }
        if (get(data + 8, 8) != right) return;
        uint64_t connection = proof(~link->secret, from, own);
        if (number >= 0 && link->players[number].token != connection) {     /* the same address started again */
            forget(link, number, true);
            number = -1;
        }
        if (number < 0) {
            for (int i = 1; i <= link->most && number < 0; i++)
                if (!link->players[i].is_used) number = i;
            if (number < 0) {
                send_simple(link, from, FULL, own, 0, 0);
                return;
            }
            Player *player = &link->players[number];
            player->is_used = player->is_ready = true;
            player->address = *from;
            player->token = connection;
            player->heard = time;
            add_event(link, 1, number, NULL, 0);
        }
        send_simple(link, from, WELCOME, own, connection, (uint64_t)number);
        return;
    }
    if (number < 0) return;
    Player *player = &link->players[number];
    if (!link->is_host && !player->is_ready) {
        if (token != link->own) return;
        if (kind == PROVE && size >= 16) {
            player->token = get(data, 8);
            send_simple(link, from, JOIN, 0, link->own, player->token);
        } else if (kind == WELCOME && size >= 16) {
            player->token = get(data, 8);
            player->is_ready = true;
            player->heard = time;
            add_event(link, 1, 0, NULL, 0);
        } else if (kind == FULL) forget(link, 0, true);
        return;
    }
    if (token != player->token) return;
    player->heard = time;
    if ((kind == PIECE || kind == MORE) && size >= 4 && size <= PIECE_SIZE + 4) came_piece(link, number, data, size, kind == MORE);
    else if (kind == HEARD && size >= 12) came_heard(player, (uint32_t)get(data, 4), get(data + 4, 8), time);
    else if (kind == FAST && size >= 4) {
        uint32_t place = (uint32_t)get(data, 4);
        if ((int32_t)(place - player->fast_in) <= 0 || link->waiting > MOST_WAITING || !is_text(data + 4, (size_t)size - 4)) return;
        player->fast_in = place;
        add_event(link, 3, number, data + 4, (size_t)size - 4);
    } else if (kind == BYE) forget(link, number, true);
}

/* Takes in everything that came, answers, and sends again what was lost */
static void work(Link *link) {
    uint8_t packet[2048];
    struct sockaddr_in from;
    double time = now();
    for (int i = 0; i < 5000; i++) {
        socklen_t length = sizeof from;
        int size = (int)recvfrom(link->socket, (char *)packet, sizeof packet, 0, (struct sockaddr *)&from, &length);
        if (size < 0) break;
        came(link, &from, packet, size, time);
    }
    for (int i = link->is_host ? 1 : 0; i <= (link->is_host ? link->most : 0); i++) {
        Player *player = &link->players[i];
        if (!player->is_used) continue;
        if (time - player->heard > SILENCE) {
            forget(link, i, true);
            continue;
        }
        if (!player->is_ready) {
            if (time - player->spoke > 0.25) {
                send_simple(link, &player->address, HELLO, 0, link->own, 0);
                player->spoke = time;
            }
            continue;
        }
        double patience = player->delay == 0 ? 0.2 : player->delay + 4 * player->wobble + 0.02;
        for (Piece *piece = player->first; piece && piece->number - player->first->number < 64; piece = piece->next) {
            double wait = patience * (piece->tries > 4 ? 8 : piece->tries > 1 ? 1 << (piece->tries - 1) : 1);
            if (!piece->tries || time - piece->sent > (wait > 1 ? 1 : wait)) send_piece(link, player, piece, time);
        }
        if (player->owes_answer || time - player->spoke > 1) send_heard(link, player, time);
    }
}

static Link *link_of(int64_t number) { return number >= 0 && number < MOST_LINKS ? links[number] : NULL; }

static const char *open_link(bool is_host, int64_t port, int64_t most, const char *address, int64_t *place) {
#if defined(_WIN32)
    static bool is_started;
    WSADATA data;
    if (!is_started && WSAStartup(MAKEWORD(2, 2), &data)) return "Windows has no network";
    is_started = true;
#endif
    int number = 0;
    while (number < MOST_LINKS && links[number]) number++;
    if (number == MOST_LINKS) return "too many connections are open";
    struct sockaddr_in to = {0};
    to.sin_family = AF_INET;
    to.sin_port = htons((uint16_t)port);
    if (!is_host) {
        struct addrinfo wish = {0}, *found = NULL;
        wish.ai_family = AF_INET;
        wish.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(address, NULL, &wish, &found) || !found) return "there is no computer with this address";
        to.sin_addr = ((struct sockaddr_in *)(void *)found->ai_addr)->sin_addr;
        freeaddrinfo(found);
    }
    Socket socket_ = socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_ == NO_SOCKET) return "the system gives no connection";
    struct sockaddr_in own = {0};
    own.sin_family = AF_INET;
    own.sin_addr.s_addr = htonl(INADDR_ANY);
    own.sin_port = is_host ? to.sin_port : 0;
    if (bind(socket_, (struct sockaddr *)&own, sizeof own)) {
        close_socket(socket_);
        return "another program uses this port";
    }
    int space = 1 << 20;
    setsockopt(socket_, SOL_SOCKET, SO_RCVBUF, (const char *)&space, sizeof space);
    setsockopt(socket_, SOL_SOCKET, SO_SNDBUF, (const char *)&space, sizeof space);
#if defined(_WIN32)
    u_long yes = 1;
    ioctlsocket(socket_, FIONBIO, &yes);
    /* otherwise a player who has left makes receiving fail for all others */
    BOOL no = FALSE;
    DWORD bytes = 0;
    WSAIoctl(socket_, _WSAIOW(IOC_VENDOR, 12), &no, sizeof no, NULL, 0, &bytes, NULL, NULL);
#else
    fcntl(socket_, F_SETFL, fcntl(socket_, F_GETFL, 0) | O_NONBLOCK);
#endif
    Link *link = calloc(1, sizeof *link);
    Player *players = calloc((size_t)most + 1, sizeof *players);
    uint64_t secret = secret_number(), attempt = secret_number();
    if (!link || !players || !secret || !attempt) {
        free(link);
        free(players);
        close_socket(socket_);
        return "the system gives no memory or no random numbers";
    }
    link->socket = socket_;
    link->is_host = is_host;
    link->most = (int)most;
    link->players = players;
    link->secret = secret;
    link->own = attempt;
    if (!is_host) {
        players[0].is_used = true;
        players[0].address = to;
        players[0].heard = now();
    }
    links[number] = link;
    *place = number;
    return "";
}

const char *kurz_online_host(int64_t port, int64_t most, int64_t *place) { return open_link(true, port, most, "", place); }
const char *kurz_online_join(const char *address, int64_t port, int64_t *place) { return open_link(false, port, 0, address, place); }

/* The next thing that happened: 0 nothing, 1 joined, 2 left, 3 a message. "from" and "words" are about it */
int64_t kurz_online_next(int64_t number) {
    Link *link = link_of(number);
    if (!link) return 0;
    if (!link->first) work(link);
    free(link->now);
    link->now = link->first;
    if (!link->now) return 0;
    link->first = link->now->next;
    if (!link->first) link->last = NULL;
    link->waiting -= link->now->size + sizeof *link->now;
    return link->now->kind;
}

int64_t kurz_online_from(int64_t number) { return link_of(number) && links[number]->now ? links[number]->now->from : 0; }
const char *kurz_online_words(int64_t number) { return link_of(number) && links[number]->now ? links[number]->now->words : ""; }

static void send_to(Link *link, int number, const char *words, size_t size, bool is_fast) {
    Player *player = &link->players[number];
    if (!player->is_ready) return;
    double time = now();
    if (is_fast) {
        uint8_t packet[PACKET_SIZE];
        int start = start_packet(packet, FAST, player->token);
        put(packet + start, ++player->fast_out, 4);
        memcpy(packet + start + 4, words, size);
        player->spoke = time;
        throw_out(link, &player->address, packet, start + 4 + (int)size);
        return;
    }
    if (player->waiting > MOST_WAITING) {          /* so slow that memory would fill up */
        send_simple(link, &player->address, BYE, player->token, 0, 0);
        forget(link, number, true);
        return;
    }
    do {
        size_t part = size > PIECE_SIZE ? PIECE_SIZE : size;
        Piece *piece = calloc(1, sizeof *piece + part);
        if (!piece) return;
        piece->number = player->next_out++;
        piece->size = (int)part;
        piece->is_more = part < size;
        memcpy(piece->data, words, part);
        if (player->last) player->last->next = piece;
        else player->first = piece;
        player->last = piece;
        player->waiting += part + sizeof *piece;
        if (piece->number - player->first->number < 64) send_piece(link, player, piece, time);
        words += part;
        size -= part;
    } while (size);
}

int64_t kurz_online_size(const char *words) { return (int64_t)strlen(words); }

/* 0: fine, 1: too long, 2: broken text */
int64_t kurz_online_send(int64_t number, int64_t to, const char *words, bool is_fast) {
    Link *link = link_of(number);
    size_t size = strlen(words);
    if (!link) return 0;
    if (size > (size_t)(is_fast ? PIECE_SIZE : MOST_MESSAGE)) return 1;
    if (!is_text((const uint8_t *)words, size)) return 2;
    if (!link->is_host) send_to(link, 0, words, size, is_fast);
    else if (to > 0 && to <= link->most) send_to(link, (int)to, words, size, is_fast);
    else if (to == 0)
        for (int i = 1; i <= link->most; i++) send_to(link, i, words, size, is_fast);
    return 0;
}

bool kurz_online_is_there(int64_t number, int64_t player) {
    Link *link = link_of(number);
    return link && player >= 0 && player <= link->most && link->players[player].is_ready;
}

/* Seconds until a message has gone there and back */
double kurz_online_delay(int64_t number, int64_t player) { return kurz_online_is_there(number, player) ? links[number]->players[player].delay : 0; }

void kurz_online_remove(int64_t number, int64_t player) {
    if (!kurz_online_is_there(number, player)) return;
    for (int i = 0; i < 3; i++) send_simple(links[number], &links[number]->players[player].address, BYE, links[number]->players[player].token, 0, 0);
    forget(links[number], (int)player, false);
}

void kurz_online_close(int64_t number) {
    Link *link = link_of(number);
    if (!link) return;
    for (int i = 0; i <= link->most; i++) {
        kurz_online_remove(number, i);
        forget(link, i, false);
    }
    while (link->first) {
        Event *next = link->first->next;
        free(link->first);
        link->first = next;
    }
    free(link->now);
    free(link->players);
    close_socket(link->socket);
    free(link);
    links[number] = NULL;
}

/* The address of this computer in its own network. Nothing is sent for it */
const char *kurz_online_address(void) {
    static char words[64];
    strcpy(words, "127.0.0.1");
    struct sockaddr_in to = {0};
    socklen_t length = sizeof to;
    to.sin_family = AF_INET;
    to.sin_port = htons(9);
    to.sin_addr.s_addr = htonl(0x08080808);
    Socket way = socket(AF_INET, SOCK_DGRAM, 0);
    if (way == NO_SOCKET) return words;
    if (!connect(way, (struct sockaddr *)&to, sizeof to) && !getsockname(way, (struct sockaddr *)&to, &length)) inet_ntop(AF_INET, &to.sin_addr, words, sizeof words);
    close_socket(way);
    return words;
}

void kurz_online_test(int64_t loss) { test_loss = (int)loss; }
