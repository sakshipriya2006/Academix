#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "database.h"

#define MAX_USERS 200
#define MAX_STUDENTS 500
#define USER_FILE "users.dat"
#define STUDENT_FILE "students.dat"

static User users[MAX_USERS];
static int user_count = 0;

static Student students[MAX_STUDENTS];
static int student_count = 0;

static void load_users_from_file(void) {
    FILE *fp = fopen(USER_FILE, "rb");
    if (!fp) {
        user_count = 1;
        strcpy(users[0].id, "admin");
        strcpy(users[0].password, "admin123");
        strcpy(users[0].role, "ADMIN");
        fp = fopen(USER_FILE, "wb");
        if (fp) {
            fwrite(&user_count, sizeof(int), 1, fp);
            fwrite(users, sizeof(User), user_count, fp);
            fclose(fp);
        }
        return;
    }
    if (fread(&user_count, sizeof(int), 1, fp) == 1) {
        if (user_count > MAX_USERS) user_count = MAX_USERS;
        fread(users, sizeof(User), user_count, fp);
    }
    fclose(fp);
}

static void save_users_to_file(void) {
    FILE *fp = fopen(USER_FILE, "wb");
    if (!fp) return;
    fwrite(&user_count, sizeof(int), 1, fp);
    fwrite(users, sizeof(User), user_count, fp);
    fclose(fp);
}

static void load_students_from_file(void) {
    FILE *fp = fopen(STUDENT_FILE, "rb");
    if (!fp) {
        student_count = 0;
        return;
    }
    if (fread(&student_count, sizeof(int), 1, fp) == 1) {
        if (student_count > MAX_STUDENTS) student_count = MAX_STUDENTS;
        fread(students, sizeof(Student), student_count, fp);
    }
    fclose(fp);
}

static void save_students_to_file(void) {
    FILE *fp = fopen(STUDENT_FILE, "wb");
    if (!fp) return;
    fwrite(&student_count, sizeof(int), 1, fp);
    fwrite(students, sizeof(Student), student_count, fp);
    fclose(fp);
}

void init_storage(void) {
    load_users_from_file();
    load_students_from_file();
}

int register_user(const char *id, const char *password, const char *role) {
    if (!id || !password || strlen(id) < 2 || strlen(password) < 3) return -1;
    for (int i = 0; i < user_count; i++) {
        if (strcmp(users[i].id, id) == 0) return 0;
    }
    if (user_count >= MAX_USERS) return -1;
    strncpy(users[user_count].id, id, 31);
    users[user_count].id[31] = '\0';
    strncpy(users[user_count].password, password, 31);
    users[user_count].password[31] = '\0';
    strncpy(users[user_count].role, (strcmp(role, "ADMIN") == 0) ? "ADMIN" : "USER", 15);
    users[user_count].role[15] = '\0';
    user_count++;
    save_users_to_file();
    return 1;
}

int authenticate_user(const char *id, const char *password, char *out_role) {
    for (int i = 0; i < user_count; i++) {
        if (strcmp(users[i].id, id) == 0 && strcmp(users[i].password, password) == 0) {
            strcpy(out_role, users[i].role);
            return 1;
        }
    }
    return 0;
}

int add_or_update_student(Student s, int allow_update) {
    for (int i = 0; i < student_count; i++) {
        if (strcmp(students[i].roll, s.roll) == 0) {
            if (!allow_update) return 0;
            students[i] = s;
            save_students_to_file();
            return 2;
        }
    }
    if (student_count >= MAX_STUDENTS) return -1;
    students[student_count++] = s;
    save_students_to_file();
    return 1;
}

int get_student_by_roll(const char *roll, Student *out_student) {
    for (int i = 0; i < student_count; i++) {
        if (strcmp(students[i].roll, roll) == 0) {
            *out_student = students[i];
            return 1;
        }
    }
    return 0;
}

void delete_student(const char *roll) {
    for (int i = 0; i < student_count; i++) {
        if (strcmp(students[i].roll, roll) == 0) {
            for (int j = i; j < student_count - 1; j++) {
                students[j] = students[j + 1];
            }
            student_count--;
            save_students_to_file();
            return;
        }
    }
}

void get_all_students_json(char *buf, size_t max_len) {
    size_t pos = 0;
    pos += snprintf(buf + pos, max_len - pos, "[");
    for (int i = 0; i < student_count; i++) {
        pos += snprintf(buf + pos, max_len - pos,
            "%s{\"roll\":\"%s\",\"name\":\"%s\",\"dept\":\"%s\",\"attendance\":%.2f,\"cie_avg\":%.2f,\"sgpa\":%.2f,\"status\":\"%s\"}",
            (i > 0) ? "," : "",
            students[i].roll, students[i].name, students[i].dept,
            students[i].attendance, students[i].cie_avg, students[i].sgpa, students[i].status);
        if (pos >= max_len - 128) break;
    }
    snprintf(buf + pos, max_len - pos, "]");
}

void get_summary_report_json(char *buf, size_t max_len) {
    int safe = 0, mod = 0, high = 0;
    float sum_sgpa = 0.0f;
    for (int i = 0; i < student_count; i++) {
        sum_sgpa += students[i].sgpa;
        if (strcmp(students[i].status, "SAFE") == 0) safe++;
        else if (strcmp(students[i].status, "MODERATE") == 0) mod++;
        else high++;
    }
    float avg = (student_count > 0) ? (sum_sgpa / student_count) : 0.0f;
    snprintf(buf, max_len, "{\"total\":%d,\"avg_sgpa\":%.2f,\"safe\":%d,\"moderate\":%d,\"high_risk\":%d}",
             student_count, avg, safe, mod, high);
}

void print_console_report(void) {
    printf("\n================ BINARY FILE SUMMARY REPORT ================\n");
    printf("Registered Accounts (users.dat): %d\n", user_count);
    printf("Stored Students   (students.dat): %d\n", student_count);
    printf("------------------------------------------------------------\n");
    for (int i = 0; i < student_count; i++) {
        printf("%-16s | %-18s | SGPA: %5.2f | %s\n",
               students[i].roll, students[i].name, students[i].sgpa, students[i].status);
    }
    printf("============================================================\n\n");
}