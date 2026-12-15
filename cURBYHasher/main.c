#define _POSIX_C_SOURCE 200809L
#include "curby.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <io.h>
#include <windows.h>
#define IS_TTY() (_isatty(_fileno(stdin)) != 0)
#define SLEEP_SEC(s) Sleep((DWORD)(s) * 1000)
#else
#include <unistd.h>
#define IS_TTY() (isatty(STDIN_FILENO) != 0)
#define SLEEP_SEC(s) sleep((unsigned int)(s))
#endif

static void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n\n", prog);
    printf("Modes:\n");
    printf("  (Default)               Single snapshot: binds password to current pulse.\n");
    printf("  --poll <seconds>        Live monitor: clears screen and updates hash on new pulses.\n");
    printf("  --verify <hash_string>  Verify password against the exact pulse in <hash_string>.\n\n");
    printf("Options:\n");
    printf("  -d, --digits <int>      Mapped digits per numerical factor (default: 1)\n");
    printf("  -c, --chain <id|alias>  CURBy chain CID or alias (default: curby-rng)\n");
    printf("                          Aliases: curby-rng, drand, curby-q, bell, timestamp, seam, weather\n");
    printf("  -m, --map <file>        Path to external mapping file (default: pair_mappings.conf)\n");
    printf("  -i, --index <int>       Specific historical pulse index (default: latest)\n");
    printf("  -p, --password <str>    Password string (prompts if omitted)\n");
    printf("  -h, --help              Show this help message\n");
}

static void print_chain_guide(void) {
    printf("\nAvailable CURBy Network Chains & Data Differences:\n");
    printf("  [1] curby-rng (Default) - Active classical 60s beacon. Includes ISO timestamp & index.\n");
    printf("  [2] drand               - Active drand.love mirror. Omits ISO timestamp; uses round/index.\n");
    printf("  [3] curby-q             - Quantum DIRNG chain (paused/historical). Multi-phase payloads.\n");
    printf("  [4] bell                - NIST Bell experiment (paused/historical). Status/result union.\n");
    printf("  [5] timestamp           - RFC 3161 TSA chain (paused/historical). Binary TSA token, no ISO timestamp.\n");
    printf("  [6] seam                - ES256 logical separator chain. Minimal timestamp-only payload.\n");
    printf("  [7] weather             - ES256 Boulder weather chain. Uses Unix 'dt' field instead of ISO timestamp.\n");
    printf("  (Or paste any full Twine chain CID starting with 'bafy...')\n");
}

static void trim_newline(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

static void print_result(const curby_result_t *res, const char *password, bool mask_chars) {
    printf("Chain             : %s\n", res->chain_label);
    printf("Chain CID         : %s\n", res->chain_cid);
    printf("Pulse Index       : %llu\n", (unsigned long long)res->pulse_index);
    printf("Timestamp (ISO)   : %s\n", res->timestamp_iso);
    printf("Timestamp (Unix)  : %lld\n", (long long)res->timestamp_unix);
    printf("128-Char Hex      : %s\n", res->pulse_hex);
    printf("Terms Used        : %d terms (Used: %d/128 chars)\n", res->complete_terms, res->used_hex_chars);
    printf("--------------------------------------------------------------------------------\n");
    printf("%-5s | %-6s | %-10s | %-22s | %-16s\n", "Pos", "Char", "ASCII Dec", "Unsigned 64-Bit Result", "Fixed-Width Hex");
    printf("--------------------------------------------------------------------------------\n");

    for (size_t i = 0; i < res->char_count; i++) {
        char ch_disp[4] = "*";
        if (!mask_chars) {
            unsigned char c = (unsigned char)password[i];
            if (isprint(c)) {
                ch_disp[0] = (char)c;
                ch_disp[1] = '\0';
            } else {
                snprintf(ch_disp, sizeof(ch_disp), "?");
            }
        }
        printf(
            "%-5zu | %-6s | %-10u | %-22llu | %s\n",
            res->steps[i].position,
            ch_disp,
            (unsigned int)res->steps[i].ascii_val,
               (unsigned long long)res->steps[i].result_u64,
               res->steps[i].hex_block
        );
    }

    printf("--------------------------------------------------------------------------------\n");
    printf("Unsigned Vector   : [");
    for (size_t i = 0; i < res->char_count; i++) {
        printf("%llu%s", (unsigned long long)res->vector[i], (i + 1 < res->char_count) ? "," : "");
    }
    printf("]\n");
    printf("Quantifiable Hash : %s\n", res->formatted_hash);
}

int main(int argc, char **argv) {
    int digits = 1;
    int poll_interval = 0;
    const char *chain_arg = NULL;
    const char *map_arg = NULL;
    const char *target_pulse = "latest";
    const char *password_arg = NULL;
    const char *verify_hash = NULL;

    char chain_buf[256] = {0};
    char map_buf[512] = {0};
    char pw_buf[512] = {0};

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "-d") == 0 || strcmp(argv[i], "--digits") == 0) && i + 1 < argc) {
            digits = (int)strtol(argv[++i], NULL, 10);
        } else if ((strcmp(argv[i], "-c") == 0 || strcmp(argv[i], "--chain") == 0) && i + 1 < argc) {
            chain_arg = argv[++i];
        } else if ((strcmp(argv[i], "-m") == 0 || strcmp(argv[i], "--map") == 0) && i + 1 < argc) {
            map_arg = argv[++i];
        } else if ((strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "--index") == 0) && i + 1 < argc) {
            target_pulse = argv[++i];
        } else if ((strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--password") == 0) && i + 1 < argc) {
            password_arg = argv[++i];
        } else if (strcmp(argv[i], "--poll") == 0 && i + 1 < argc) {
            poll_interval = (int)strtol(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--verify") == 0 && i + 1 < argc) {
            verify_hash = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "Unknown or incomplete option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (digits < 1) {
        fprintf(stderr, "Error: Digits must be >= 1.\n");
        return 1;
    }

    const char *non_interactive = getenv("CURBY_NONINTERACTIVE");
    bool interactive = (!non_interactive || non_interactive[0] == '\0') && IS_TTY();

    if (!chain_arg && interactive) {
        print_chain_guide();
        printf("Select CURBy chain [1-7, alias, or CID] [default: curby-rng]: ");
        fflush(stdout);
        if (fgets(chain_buf, sizeof(chain_buf), stdin)) {
            trim_newline(chain_buf);
            if (chain_buf[0] != '\0') chain_arg = chain_buf;
        }
    }

    if (!map_arg && interactive) {
        printf("Enter path to mapping file [%s]: ", CURBY_DEFAULT_MAP_PATH);
        fflush(stdout);
        if (fgets(map_buf, sizeof(map_buf), stdin)) {
            trim_newline(map_buf);
            if (map_buf[0] != '\0') map_arg = map_buf;
        }
    }

    if (!password_arg) {
        if (!interactive) {
            fprintf(stderr, "Error: Password cannot be empty.\n");
            return 1;
        }
        printf("Enter password: ");
        fflush(stdout);
        if (fgets(pw_buf, sizeof(pw_buf), stdin)) {
            trim_newline(pw_buf);
            password_arg = pw_buf;
        }
    }

    if (!password_arg || password_arg[0] == '\0') {
        fprintf(stderr, "Error: Password cannot be empty.\n");
        return 1;
    }

    /* Mode 1: Verification */
    if (verify_hash) {
        bool is_match = false;
        curby_result_t res;
        memset(&res, 0, sizeof(res));

        curby_status_t st = curby_verify_password_live(
            password_arg, chain_arg, verify_hash, map_arg, &is_match, &res
        );

        if (res.formatted_hash) {
            print_result(&res, password_arg, true);
            printf("--------------------------------------------------------------------------------\n");
        }

        if (st == CURBY_OK && is_match) {
            printf("VERIFICATION      : [MATCH] Password verified against Pulse #%llu.\n",
                   (unsigned long long)res.pulse_index);
            curby_free_result(&res);
            return 0;
        } else {
            fprintf(stderr, "VERIFICATION      : [MISMATCH / ERROR] %s\n", curby_strerror(st));
            curby_free_result(&res);
            return 1;
        }
    }

    /* Mode 2: Live Polling */
    if (poll_interval > 0) {
        uint64_t last_idx = UINT64_MAX;
        for (;;) {
            curby_result_t res;
            curby_status_t st = curby_hash_password_live(
                password_arg, chain_arg, "latest", map_arg, digits, &res
            );
            if (st != CURBY_OK) {
                fprintf(stderr, "\nError: %s\n", curby_strerror(st));
                curby_free_result(&res);
            } else if (res.pulse_index != last_idx) {
                last_idx = res.pulse_index;
                printf("\033[2J\033[H");
                printf("=== CURBy LIVE BEACON MONITOR (Polling every %ds | Ctrl+C to stop) ===\n", poll_interval);
                print_result(&res, password_arg, true);
                curby_free_result(&res);
            } else {
                printf("\rWaiting for new pulse... (Current: #%llu)", (unsigned long long)last_idx);
                fflush(stdout);
                curby_free_result(&res);
            }
            SLEEP_SEC(poll_interval);
        }
    }

    /* Mode 3: Single Snapshot */
    curby_result_t res;
    curby_status_t st = curby_hash_password_live(
        password_arg, chain_arg, target_pulse, map_arg, digits, &res
    );
    if (st != CURBY_OK) {
        fprintf(stderr, "Error: %s\n", curby_strerror(st));
        curby_free_result(&res);
        return 1;
    }

    print_result(&res, password_arg, false);
    curby_free_result(&res);
    return 0;
}
