#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mongoose.h"
#include "database.h"
#include "logic.h"

static void get_param(struct mg_http_message *hm, const char *name, char *dst, size_t dst_len) {
    if (mg_http_get_var(&hm->query, name, dst, dst_len) <= 0) {
        dst[0] = '\0';
    }
}

static float get_param_f(struct mg_http_message *hm, const char *name) {
    char buf[32];
    get_param(hm, name, buf, sizeof(buf));
    return buf[0] ? (float)atof(buf) : -1.0f;
}

static void fn(struct mg_connection *c, int ev, void *ev_data) {
    if (ev == MG_EV_HTTP_MSG) {
        struct mg_http_message *hm = (struct mg_http_message *)ev_data;

        if (mg_match(hm->uri, mg_str("/api/register"), NULL)) {
            char id[32], pass[32], role[16];
            get_param(hm, "id", id, sizeof(id));
            get_param(hm, "pass", pass, sizeof(pass));
            get_param(hm, "role", role, sizeof(role));
            int res = register_user(id, pass, role);
            if (res == 1) mg_http_reply(c, 200, "Content-Type: application/json\r\n", "{\"ok\":true}");
            else if (res == 0) mg_http_reply(c, 200, "Content-Type: application/json\r\n", "{\"ok\":false,\"error\":\"Duplicate User ID already exists.\"}");
            else mg_http_reply(c, 200, "Content-Type: application/json\r\n", "{\"ok\":false,\"error\":\"Invalid ID or Password length.\"}");
        }
        else if (mg_match(hm->uri, mg_str("/api/login"), NULL)) {
            char id[32], pass[32], role[16];
            get_param(hm, "id", id, sizeof(id));
            get_param(hm, "pass", pass, sizeof(pass));
            if (authenticate_user(id, pass, role)) {
                mg_http_reply(c, 200, "Content-Type: application/json\r\n", "{\"ok\":true,\"role\":\"%s\"}", role);
            } else {
                mg_http_reply(c, 200, "Content-Type: application/json\r\n", "{\"ok\":false}");
            }
        }
        else if (mg_match(hm->uri, mg_str("/api/students"), NULL)) {
            char *json = (char *)malloc(65536);
            get_all_students_json(json, 65536);
            mg_http_reply(c, 200, "Content-Type: application/json\r\n", "%s", json);
            free(json);
        }
        else if (mg_match(hm->uri, mg_str("/api/report"), NULL)) {
            char rep[256];
            get_summary_report_json(rep, sizeof(rep));
            mg_http_reply(c, 200, "Content-Type: application/json\r\n", "%s", rep);
        }
        else if (mg_match(hm->uri, mg_str("/api/myrecord"), NULL)) {
            char roll[32];
            get_param(hm, "roll", roll, sizeof(roll));
            Student s;
            if (get_student_by_roll(roll, &s)) {
                mg_http_reply(c, 200, "Content-Type: application/json\r\n",
                    "{\"found\":true,\"roll\":\"%s\",\"name\":\"%s\",\"dept\":\"%s\",\"attendance\":%.2f,\"cie_avg\":%.2f,\"sgpa\":%.2f,\"status\":\"%s\"}",
                    s.roll, s.name, s.dept, s.attendance, s.cie_avg, s.sgpa, s.status);
            } else {
                mg_http_reply(c, 200, "Content-Type: application/json\r\n", "{\"found\":false}");
            }
        }
        else if (mg_match(hm->uri, mg_str("/api/save"), NULL)) {
            Student s;
            char upd_str[8];
            get_param(hm, "update", upd_str, sizeof(upd_str));
            int is_update = atoi(upd_str);

            get_param(hm, "roll", s.roll, sizeof(s.roll));
            get_param(hm, "name", s.name, sizeof(s.name));
            get_param(hm, "dept", s.dept, sizeof(s.dept));
            s.attendance = get_param_f(hm, "att");

            float c1 = get_param_f(hm, "c1");
            float c2 = get_param_f(hm, "c2");
            float c3 = get_param_f(hm, "c3");
            float m1 = get_param_f(hm, "m1");
            float m2 = get_param_f(hm, "m2");
            float m3 = get_param_f(hm, "m3");
            float m4 = get_param_f(hm, "m4");
            float m5 = get_param_f(hm, "m5");

            if (strlen(s.roll) == 0 || strlen(s.name) == 0 || !validate_academic_inputs(s.attendance, c1, c2, c3, m1, m2, m3, m4, m5)) {
                mg_http_reply(c, 200, "Content-Type: application/json\r\n",
                    "{\"ok\":false,\"error\":\"Validation failed: Check Roll/Name or marks/attendance limits.\"}");
                return;
            }

            compute_student_metrics(&s, c1, c2, c3, m1, m2, m3, m4, m5);
            int saved = add_or_update_student(s, is_update);
            if (saved == 0) {
                mg_http_reply(c, 200, "Content-Type: application/json\r\n",
                    "{\"ok\":false,\"error\":\"Duplicate Roll Number! Use Update button instead.\"}");
                return;
            }

            mg_http_reply(c, 200, "Content-Type: application/json\r\n",
                "{\"ok\":true,\"sgpa\":%.2f,\"cie_avg\":%.2f,\"status\":\"%s\"}",
                s.sgpa, s.cie_avg, s.status);
        }
        else if (mg_match(hm->uri, mg_str("/api/delete"), NULL)) {
            char roll[32];
            get_param(hm, "roll", roll, sizeof(roll));
            delete_student(roll);
            mg_http_reply(c, 200, "Content-Type: application/json\r\n", "{\"deleted\":true}");
        }
        else if (mg_match(hm->uri, mg_str("/api/stress"), NULL)) {
            char report[128];
            run_stress_test(report, sizeof(report));
            mg_http_reply(c, 200, "Content-Type: application/json\r\n", "%s", report);
        }
        else {
            struct mg_http_serve_opts opts = {.root_dir = "."};
            mg_http_serve_dir(c, hm, &opts);
        }
    }
}

int main(void) {
    init_storage();
    int choice = 0;

    while (1) {
        printf("\n============================================\n");
        printf("   ACADEMIX - ROLE-BASED C SYSTEM MENU\n");
        printf("============================================\n");
        printf(" 1. Start Role-Based Web Dashboard (Port 8000)\n");
        printf(" 2. View Binary File Summary Report (Console)\n");
        printf(" 3. Exit Program\n");
        printf("Enter choice (1-3): ");
        if (scanf("%d", &choice) != 1) break;

        if (choice == 1) {
            struct mg_mgr mgr;
            mg_mgr_init(&mgr);
            mg_http_listen(&mgr, "http://127.0.0.1:8000", fn, NULL);
            printf("\n[RUNNING] Open Chrome at http://localhost:8000\n");
            printf("[INFO] Default Admin Login -> ID: admin | Pass: admin123\n");
            printf("[INFO] Press Ctrl+C to stop server.\n");
            for (;;) mg_mgr_poll(&mgr, 1000);
            mg_mgr_free(&mgr);
            break;
        } else if (choice == 2) {
            print_console_report();
        } else if (choice == 3) {
            break;
        } else {
            printf("Invalid choice. Enter 1, 2, or 3.\n");
        }
    }
    return 0;
}
