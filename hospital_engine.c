#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_NAME 80
#define MAX_DEPT 50
#define MAX_SYMPTOM 120
#define MAX_TIME 20
#define MAX_HISTORY 100

/*
 * MIT HOSPITAL - Core Engine in C
 * Primary Data Structure  : Circular Doubly Linked List (Priority Patient Queue)
 * Secondary Data Structure: Stack (Discharge History & Undo)
 * Persistence             : C File Handling (data/patients.txt & data/history.txt)
 */

typedef struct Patient {
    int id;
    char name[MAX_NAME];
    int age;
    char gender[16];
    char department[MAX_DEPT];
    char symptoms[MAX_SYMPTOM];
    int priority; /* 1 = Emergency, 2 = Urgent, 3 = Regular */
    char arrival_time[MAX_TIME];
    struct Patient *prev;
    struct Patient *next;
} Patient;

typedef struct HistoryRecord {
    int id;
    char name[MAX_NAME];
    int age;
    char gender[16];
    char department[MAX_DEPT];
    char symptoms[MAX_SYMPTOM];
    int priority;
    char arrival_time[MAX_TIME];
    char discharged_time[MAX_TIME];
} HistoryRecord;

typedef struct {
    HistoryRecord items[MAX_HISTORY];
    int top;
} DischargeStack;

Patient *head = NULL;
DischargeStack historyStack;
int nextPatientId = 1006;

const char *PATIENTS_FILE = "data/patients.txt";
const char *HISTORY_FILE  = "data/history.txt";

/* ---------------- Helper Functions ---------------- */

void safeCopy(char *dst, size_t dstSize, const char *src) {
    if (!dst || dstSize == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, dstSize, "%s", src);
}

void initStack(DischargeStack *s) {
    s->top = -1;
}

int isStackEmpty(DischargeStack *s) {
    return s->top == -1;
}

int isStackFull(DischargeStack *s) {
    return s->top >= MAX_HISTORY - 1;
}

void pushHistory(DischargeStack *s, HistoryRecord rec) {
    if (isStackFull(s)) {
        for (int i = 0; i < MAX_HISTORY - 1; i++) {
            s->items[i] = s->items[i + 1];
        }
        s->top = MAX_HISTORY - 2;
    }
    s->items[++(s->top)] = rec;
}

int popHistory(DischargeStack *s, HistoryRecord *out) {
    if (isStackEmpty(s)) return 0;
    *out = s->items[(s->top)--];
    return 1;
}

void sanitizeField(char *str) {
    for (int i = 0; str[i]; i++) {
        if (str[i] == '|' || str[i] == '\n' || str[i] == '\r') {
            str[i] = ' ';
        }
    }
}

void printJsonEscaped(const char *str) {
    putchar('"');
    for (int i = 0; str[i]; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c == '"') printf("\\\"");
        else if (c == '\\') printf("\\\\");
        else if (c == '\n') printf("\\n");
        else if (c == '\r') printf("\\r");
        else if (c == '\t') printf("\\t");
        else if (c < 32) printf(" ");
        else putchar(c);
    }
    putchar('"');
}

void toLowerStr(char *dst, const char *src, size_t maxLen) {
    size_t i = 0;
    for (; src[i] && i < maxLen - 1; i++) {
        dst[i] = (char)tolower((unsigned char)src[i]);
    }
    dst[i] = '\0';
}

/* ---------------- Circular Doubly Linked List Operations ---------------- */

Patient *createNode(int id, const char *name, int age, const char *gender,
                    const char *dept, const char *symptoms, int priority,
                    const char *arrival_time) {
    Patient *node = (Patient *)malloc(sizeof(Patient));
    if (!node) return NULL;
    node->id = id;
    safeCopy(node->name, sizeof(node->name), name);
    node->age = age;
    safeCopy(node->gender, sizeof(node->gender), gender);
    safeCopy(node->department, sizeof(node->department), dept);
    safeCopy(node->symptoms, sizeof(node->symptoms), symptoms);
    node->priority = (priority >= 1 && priority <= 3) ? priority : 3;
    safeCopy(node->arrival_time, sizeof(node->arrival_time), arrival_time);

    sanitizeField(node->name);
    sanitizeField(node->gender);
    sanitizeField(node->department);
    sanitizeField(node->symptoms);
    sanitizeField(node->arrival_time);

    node->prev = node->next = node;
    return node;
}

/* Priority-ordered insertion into Circular Doubly Linked List (FCFS within same priority) */
void insertPriorityCDLL(Patient *newNode) {
    if (!newNode) return;
    if (head == NULL) {
        head = newNode;
        head->next = head;
        head->prev = head;
        return;
    }

    if (newNode->priority < head->priority) {
        Patient *tail = head->prev;
        newNode->next = head;
        newNode->prev = tail;
        tail->next = newNode;
        head->prev = newNode;
        head = newNode;
        return;
    }

    Patient *curr = head->next;
    while (curr != head && curr->priority <= newNode->priority) {
        curr = curr->next;
    }

    Patient *prevNode = curr->prev;
    prevNode->next = newNode;
    newNode->prev = prevNode;
    newNode->next = curr;
    curr->prev = newNode;
}

void appendTailCDLL(Patient *newNode) {
    if (!newNode) return;
    if (head == NULL) {
        head = newNode;
        head->next = head;
        head->prev = head;
        return;
    }
    Patient *tail = head->prev;
    tail->next = newNode;
    newNode->prev = tail;
    newNode->next = head;
    head->prev = newNode;
}

Patient *dequeueHeadCDLL(void) {
    if (head == NULL) return NULL;
    Patient *removed = head;
    if (head->next == head) {
        head = NULL;
    } else {
        Patient *tail = head->prev;
        head = head->next;
        head->prev = tail;
        tail->next = head;
    }
    removed->next = removed->prev = NULL;
    return removed;
}

int deleteByIdCDLL(int targetId) {
    if (head == NULL) return 0;
    Patient *curr = head;
    do {
        if (curr->id == targetId) {
            if (curr->next == curr) {
                head = NULL;
            } else {
                curr->prev->next = curr->next;
                curr->next->prev = curr->prev;
                if (curr == head) head = curr->next;
            }
            free(curr);
            return 1;
        }
        curr = curr->next;
    } while (curr != head);
    return 0;
}

int updatePriorityCDLL(int targetId, int newPriority) {
    if (head == NULL || newPriority < 1 || newPriority > 3) return 0;
    Patient *curr = head;
    do {
        if (curr->id == targetId) {
            if (curr->next == curr) {
                head = NULL;
            } else {
                curr->prev->next = curr->next;
                curr->next->prev = curr->prev;
                if (curr == head) head = curr->next;
            }
            curr->priority = newPriority;
            curr->prev = curr->next = curr;
            insertPriorityCDLL(curr);
            return 1;
        }
        curr = curr->next;
    } while (curr != head);
    return 0;
}

int countPatientsCDLL(void) {
    if (head == NULL) return 0;
    int count = 0;
    Patient *curr = head;
    do {
        count++;
        curr = curr->next;
    } while (curr != head);
    return count;
}

void swapPatientData(Patient *a, Patient *b) {
    int tmpId = a->id; a->id = b->id; b->id = tmpId;
    int tmpAge = a->age; a->age = b->age; b->age = tmpAge;
    int tmpPrio = a->priority; a->priority = b->priority; b->priority = tmpPrio;

    char tmpName[MAX_NAME]; safeCopy(tmpName, sizeof(tmpName), a->name); safeCopy(a->name, sizeof(a->name), b->name); safeCopy(b->name, sizeof(b->name), tmpName);
    char tmpGender[16]; safeCopy(tmpGender, sizeof(tmpGender), a->gender); safeCopy(a->gender, sizeof(a->gender), b->gender); safeCopy(b->gender, sizeof(b->gender), tmpGender);
    char tmpDept[MAX_DEPT]; safeCopy(tmpDept, sizeof(tmpDept), a->department); safeCopy(a->department, sizeof(a->department), b->department); safeCopy(b->department, sizeof(b->department), tmpDept);
    char tmpSymp[MAX_SYMPTOM]; safeCopy(tmpSymp, sizeof(tmpSymp), a->symptoms); safeCopy(a->symptoms, sizeof(a->symptoms), b->symptoms); safeCopy(b->symptoms, sizeof(b->symptoms), tmpSymp);
    char tmpTime[MAX_TIME]; safeCopy(tmpTime, sizeof(tmpTime), a->arrival_time); safeCopy(a->arrival_time, sizeof(a->arrival_time), b->arrival_time); safeCopy(b->arrival_time, sizeof(b->arrival_time), tmpTime);
}

void sortCDLL(const char *mode) {
    int n = countPatientsCDLL();
    if (n <= 1) return;

    int swapped;
    do {
        swapped = 0;
        Patient *curr = head;
        for (int i = 0; i < n - 1; i++) {
            Patient *nxt = curr->next;
            int shouldSwap = 0;
            if (strcmp(mode, "priority") == 0) {
                if (curr->priority > nxt->priority ||
                    (curr->priority == nxt->priority && curr->id > nxt->id)) {
                    shouldSwap = 1;
                }
            } else if (strcmp(mode, "age_desc") == 0) {
                if (curr->age < nxt->age) shouldSwap = 1;
            } else if (strcmp(mode, "age_asc") == 0) {
                if (curr->age > nxt->age) shouldSwap = 1;
            } else if (strcmp(mode, "name") == 0) {
                char n1[MAX_NAME], n2[MAX_NAME];
                toLowerStr(n1, curr->name, sizeof(n1));
                toLowerStr(n2, nxt->name, sizeof(n2));
                if (strcmp(n1, n2) > 0) shouldSwap = 1;
            } else if (strcmp(mode, "id") == 0) {
                if (curr->id > nxt->id) shouldSwap = 1;
            }
            if (shouldSwap) {
                swapPatientData(curr, nxt);
                swapped = 1;
            }
            curr = curr->next;
        }
    } while (swapped);
}

void freeCDLL(void) {
    if (head == NULL) return;
    Patient *curr = head->next;
    while (curr != head) {
        Patient *tmp = curr;
        curr = curr->next;
        free(tmp);
    }
    free(head);
    head = NULL;
}

/* ---------------- C File Handling (Load / Save / Seed) ---------------- */

void saveToFiles(void) {
    FILE *fp = fopen(PATIENTS_FILE, "w");
    if (fp) {
        fprintf(fp, "NEXT_ID|%d\n", nextPatientId);
        if (head != NULL) {
            Patient *curr = head;
            do {
                fprintf(fp, "%d|%s|%d|%s|%s|%s|%d|%s\n",
                        curr->id, curr->name, curr->age, curr->gender,
                        curr->department, curr->symptoms, curr->priority,
                        curr->arrival_time);
                curr = curr->next;
            } while (curr != head);
        }
        fclose(fp);
    }

    FILE *fh = fopen(HISTORY_FILE, "w");
    if (fh) {
        for (int i = 0; i <= historyStack.top; i++) {
            HistoryRecord *r = &historyStack.items[i];
            fprintf(fh, "%d|%s|%d|%s|%s|%s|%d|%s|%s\n",
                    r->id, r->name, r->age, r->gender,
                    r->department, r->symptoms, r->priority,
                    r->arrival_time, r->discharged_time);
        }
        fclose(fh);
    }
}

void seedDefaultData(void) {
    freeCDLL();
    initStack(&historyStack);
    nextPatientId = 1006;

    insertPriorityCDLL(createNode(1001, "Ramesh Kulkarni", 64, "Male", "Cardiology", "Chest tightness and shortness of breath", 1, "09:10 AM"));
    insertPriorityCDLL(createNode(1002, "Ananya Deshmukh", 28, "Female", "Emergency", "High fever with severe dehydration", 1, "09:18 AM"));
    insertPriorityCDLL(createNode(1003, "Vikram Hegde", 45, "Male", "Orthopedics", "Suspected right wrist fracture after fall", 2, "09:25 AM"));
    insertPriorityCDLL(createNode(1004, "Meera Nair", 8, "Female", "Pediatrics", "Persistent earache and mild fever", 2, "09:32 AM"));
    insertPriorityCDLL(createNode(1005, "Suresh Gowda", 52, "Male", "General Medicine", "Routine blood pressure follow-up", 3, "09:40 AM"));

    HistoryRecord h1 = {998, "Kavitha Rao", 36, "Female", "General Medicine", "Seasonal flu consultation", 3, "08:30 AM", "08:55 AM"};
    HistoryRecord h2 = {999, "Deepak Shetty", 58, "Male", "Cardiology", "Routine ECG review", 2, "08:45 AM", "09:05 AM"};
    pushHistory(&historyStack, h1);
    pushHistory(&historyStack, h2);

    saveToFiles();
}

void loadFromFiles(void) {
    freeCDLL();
    initStack(&historyStack);

    FILE *fp = fopen(PATIENTS_FILE, "r");
    if (!fp) {
        seedDefaultData();
        return;
    }

    char line[512];
    int maxSeenId = 1000;
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strlen(line) == 0) continue;

        if (strncmp(line, "NEXT_ID|", 8) == 0) {
            nextPatientId = atoi(line + 8);
            continue;
        }

        char *tokens[8];
        int count = 0;
        char *p = line;
        while (count < 8) {
            tokens[count++] = p;
            char *bar = strchr(p, '|');
            if (!bar) break;
            *bar = '\0';
            p = bar + 1;
        }

        if (count >= 8) {
            int id = atoi(tokens[0]);
            int age = atoi(tokens[2]);
            int priority = atoi(tokens[6]);
            appendTailCDLL(createNode(id, tokens[1], age, tokens[3], tokens[4], tokens[5], priority, tokens[7]));
            if (id > maxSeenId) maxSeenId = id;
        }
    }
    fclose(fp);

    FILE *fh = fopen(HISTORY_FILE, "r");
    if (fh) {
        while (fgets(line, sizeof(line), fh)) {
            line[strcspn(line, "\r\n")] = '\0';
            if (strlen(line) == 0) continue;
            char *tokens[9];
            int count = 0;
            char *p = line;
            while (count < 9) {
                tokens[count++] = p;
                char *bar = strchr(p, '|');
                if (!bar) break;
                *bar = '\0';
                p = bar + 1;
            }
            if (count >= 9) {
                HistoryRecord r;
                memset(&r, 0, sizeof(r));
                r.id = atoi(tokens[0]);
                safeCopy(r.name, sizeof(r.name), tokens[1]);
                r.age = atoi(tokens[2]);
                safeCopy(r.gender, sizeof(r.gender), tokens[3]);
                safeCopy(r.department, sizeof(r.department), tokens[4]);
                safeCopy(r.symptoms, sizeof(r.symptoms), tokens[5]);
                r.priority = atoi(tokens[6]);
                safeCopy(r.arrival_time, sizeof(r.arrival_time), tokens[7]);
                safeCopy(r.discharged_time, sizeof(r.discharged_time), tokens[8]);
                pushHistory(&historyStack, r);
                if (r.id > maxSeenId) maxSeenId = r.id;
            }
        }
        fclose(fh);
    }

    if (nextPatientId <= maxSeenId) nextPatientId = maxSeenId + 1;
}

/* ---------------- JSON Output for Python Bridge ---------------- */

void printStateJson(int ok, const char *message, const char *searchQuery) {
    char lowerQuery[128] = "";
    if (searchQuery && strlen(searchQuery) > 0) {
        toLowerStr(lowerQuery, searchQuery, sizeof(lowerQuery));
    }

    printf("{\"ok\":%s,\"message\":", ok ? "true" : "false");
    printJsonEscaped(message);
    printf(",\"next_id\":%d,\"patients\":[", nextPatientId);

    int first = 1;
    if (head != NULL) {
        Patient *curr = head;
        do {
            int match = 1;
            if (strlen(lowerQuery) > 0) {
                char lName[MAX_NAME], lDept[MAX_DEPT], lSymp[MAX_SYMPTOM], idStr[16];
                toLowerStr(lName, curr->name, sizeof(lName));
                toLowerStr(lDept, curr->department, sizeof(lDept));
                toLowerStr(lSymp, curr->symptoms, sizeof(lSymp));
                snprintf(idStr, sizeof(idStr), "%d", curr->id);
                if (!strstr(lName, lowerQuery) && !strstr(lDept, lowerQuery) &&
                    !strstr(lSymp, lowerQuery) && !strstr(idStr, lowerQuery)) {
                    match = 0;
                }
            }
            if (match) {
                if (!first) putchar(',');
                first = 0;
                printf("{\"id\":%d,\"name\":", curr->id);
                printJsonEscaped(curr->name);
                printf(",\"age\":%d,\"gender\":", curr->age);
                printJsonEscaped(curr->gender);
                printf(",\"department\":");
                printJsonEscaped(curr->department);
                printf(",\"symptoms\":");
                printJsonEscaped(curr->symptoms);
                printf(",\"priority\":%d,\"arrival_time\":", curr->priority);
                printJsonEscaped(curr->arrival_time);
                putchar('}');
            }
            curr = curr->next;
        } while (curr != head);
    }

    printf("],\"history\":[");
    first = 1;
    for (int i = historyStack.top; i >= 0; i--) {
        HistoryRecord *r = &historyStack.items[i];
        if (!first) putchar(',');
        first = 0;
        printf("{\"id\":%d,\"name\":", r->id);
        printJsonEscaped(r->name);
        printf(",\"age\":%d,\"gender\":", r->age);
        printJsonEscaped(r->gender);
        printf(",\"department\":");
        printJsonEscaped(r->department);
        printf(",\"symptoms\":");
        printJsonEscaped(r->symptoms);
        printf(",\"priority\":%d,\"arrival_time\":", r->priority);
        printJsonEscaped(r->arrival_time);
        printf(",\"discharged_time\":");
        printJsonEscaped(r->discharged_time);
        putchar('}');
    }
    printf("]}\n");
}

/* ---------------- Interactive Console Mode (Standalone C Demo) ---------------- */

void runInteractiveMenu(void) {
    int choice;
    loadFromFiles();
    while (1) {
        printf("\n=============================================\n");
        printf("        MIT HOSPITAL - CONSOLE ENGINE        \n");
        printf("=============================================\n");
        printf("1. Register New Patient\n");
        printf("2. Call Next Patient (Treat & Discharge)\n");
        printf("3. Undo Last Discharge\n");
        printf("4. View Waiting Queue\n");
        printf("5. Search Patient\n");
        printf("6. Remove Patient by Token ID\n");
        printf("7. Sort Waiting Queue\n");
        printf("8. View Recently Discharged\n");
        printf("0. Exit\n");
        printf("Enter choice: ");
        if (scanf("%d", &choice) != 1) break;
        getchar();

        if (choice == 0) break;
        else if (choice == 1) {
            char name[MAX_NAME], gender[16], dept[MAX_DEPT], symp[MAX_SYMPTOM], atime[MAX_TIME];
            int age, prio;
            printf("Patient Name: ");
            if (!fgets(name, sizeof(name), stdin)) break;
            name[strcspn(name, "\n")] = 0;
            printf("Age: ");
            if (scanf("%d", &age) != 1) break;
            getchar();
            printf("Gender (Male/Female/Other): ");
            if (!fgets(gender, sizeof(gender), stdin)) break;
            gender[strcspn(gender, "\n")] = 0;
            printf("Department: ");
            if (!fgets(dept, sizeof(dept), stdin)) break;
            dept[strcspn(dept, "\n")] = 0;
            printf("Symptoms: ");
            if (!fgets(symp, sizeof(symp), stdin)) break;
            symp[strcspn(symp, "\n")] = 0;
            printf("Priority (1=Emergency, 2=Urgent, 3=Regular): ");
            if (scanf("%d", &prio) != 1) break;
            getchar();
            printf("Arrival Time (e.g. 10:15 AM): ");
            if (!fgets(atime, sizeof(atime), stdin)) break;
            atime[strcspn(atime, "\n")] = 0;

            int id = nextPatientId++;
            insertPriorityCDLL(createNode(id, name, age, gender, dept, symp, prio, atime));
            saveToFiles();
            printf("Registered %s with Token #%d.\n", name, id);
        } else if (choice == 2) {
            Patient *p = dequeueHeadCDLL();
            if (!p) {
                printf("Waiting queue is empty.\n");
            } else {
                HistoryRecord r;
                memset(&r, 0, sizeof(r));
                r.id = p->id;
                safeCopy(r.name, sizeof(r.name), p->name);
                r.age = p->age;
                safeCopy(r.gender, sizeof(r.gender), p->gender);
                safeCopy(r.department, sizeof(r.department), p->department);
                safeCopy(r.symptoms, sizeof(r.symptoms), p->symptoms);
                r.priority = p->priority;
                safeCopy(r.arrival_time, sizeof(r.arrival_time), p->arrival_time);
                safeCopy(r.discharged_time, sizeof(r.discharged_time), "Now");
                pushHistory(&historyStack, r);
                printf("Called & Discharged: #%d %s (%s)\n", p->id, p->name, p->department);
                free(p);
                saveToFiles();
            }
        } else if (choice == 3) {
            HistoryRecord r;
            if (!popHistory(&historyStack, &r)) {
                printf("No discharged records to restore.\n");
            } else {
                insertPriorityCDLL(createNode(r.id, r.name, r.age, r.gender, r.department, r.symptoms, r.priority, r.arrival_time));
                saveToFiles();
                printf("Restored #%d %s back to waiting queue.\n", r.id, r.name);
            }
        } else if (choice == 4) {
            if (!head) { printf("Waiting queue is empty.\n"); continue; }
            printf("\n--- WAITING QUEUE ---\n");
            Patient *c = head;
            do {
                const char *pLbl = c->priority == 1 ? "Emergency" : (c->priority == 2 ? "Urgent" : "Regular");
                printf("#%d | %-20s | %2d yrs | %-16s | %-9s | %s\n",
                       c->id, c->name, c->age, c->department, pLbl, c->arrival_time);
                c = c->next;
            } while (c != head);
        } else if (choice == 5) {
            char q[80], lq[80];
            printf("Enter name or department to search: ");
            if (!fgets(q, sizeof(q), stdin)) break;
            q[strcspn(q, "\n")] = 0;
            toLowerStr(lq, q, sizeof(lq));
            int found = 0;
            if (head) {
                Patient *c = head;
                do {
                    char ln[MAX_NAME], ld[MAX_DEPT];
                    toLowerStr(ln, c->name, sizeof(ln));
                    toLowerStr(ld, c->department, sizeof(ld));
                    if (strstr(ln, lq) || strstr(ld, lq)) {
                        printf("Match: #%d %s (%s)\n", c->id, c->name, c->department);
                        found = 1;
                    }
                    c = c->next;
                } while (c != head);
            }
            if (!found) printf("No matching patients found.\n");
        } else if (choice == 6) {
            int id;
            printf("Enter Token ID to remove: ");
            if (scanf("%d", &id) != 1) break;
            if (deleteByIdCDLL(id)) {
                saveToFiles();
                printf("Removed Token #%d.\n", id);
            } else {
                printf("Token #%d not found.\n", id);
            }
        } else if (choice == 7) {
            int sm;
            printf("Sort by (1=Priority, 2=Age High-Low, 3=Name A-Z): ");
            if (scanf("%d", &sm) != 1) break;
            if (sm == 1) sortCDLL("priority");
            else if (sm == 2) sortCDLL("age_desc");
            else sortCDLL("name");
            saveToFiles();
            printf("Queue sorted.\n");
        } else if (choice == 8) {
            if (isStackEmpty(&historyStack)) { printf("No discharged patients yet.\n"); continue; }
            printf("\n--- RECENTLY DISCHARGED ---\n");
            for (int i = historyStack.top; i >= 0; i--) {
                HistoryRecord *r = &historyStack.items[i];
                printf("#%d | %-20s | %-16s | Discharged: %s\n", r->id, r->name, r->department, r->discharged_time);
            }
        }
    }
    freeCDLL();
}

/* ---------------- Main Entry Point (CLI for Python Backend) ---------------- */

int main(int argc, char *argv[]) {
    if (argc < 2) {
        runInteractiveMenu();
        return 0;
    }

    const char *cmd = argv[1];
    loadFromFiles();

    if (strcmp(cmd, "list") == 0) {
        printStateJson(1, "Loaded queue", NULL);
    } else if (strcmp(cmd, "add") == 0 && argc >= 9) {
        int id = nextPatientId++;
        int age = atoi(argv[3]);
        int priority = atoi(argv[7]);
        Patient *p = createNode(id, argv[2], age, argv[4], argv[5], argv[6], priority, argv[8]);
        insertPriorityCDLL(p);
        saveToFiles();
        char msg[160];
        snprintf(msg, sizeof(msg), "Patient %s registered (Token #%d)", argv[2], id);
        printStateJson(1, msg, NULL);
    } else if (strcmp(cmd, "call_next") == 0) {
        const char *dischargeTime = (argc >= 3) ? argv[2] : "Just now";
        Patient *p = dequeueHeadCDLL();
        if (!p) {
            printStateJson(0, "No patients waiting in the queue", NULL);
        } else {
            HistoryRecord rec;
            memset(&rec, 0, sizeof(rec));
            rec.id = p->id;
            safeCopy(rec.name, sizeof(rec.name), p->name);
            rec.age = p->age;
            safeCopy(rec.gender, sizeof(rec.gender), p->gender);
            safeCopy(rec.department, sizeof(rec.department), p->department);
            safeCopy(rec.symptoms, sizeof(rec.symptoms), p->symptoms);
            rec.priority = p->priority;
            safeCopy(rec.arrival_time, sizeof(rec.arrival_time), p->arrival_time);
            safeCopy(rec.discharged_time, sizeof(rec.discharged_time), dischargeTime);
            sanitizeField(rec.discharged_time);

            pushHistory(&historyStack, rec);
            char msg[160];
            snprintf(msg, sizeof(msg), "%s (Token #%d) called for consultation", p->name, p->id);
            free(p);
            saveToFiles();
            printStateJson(1, msg, NULL);
        }
    } else if (strcmp(cmd, "undo") == 0) {
        HistoryRecord rec;
        if (!popHistory(&historyStack, &rec)) {
            printStateJson(0, "No recent discharge to undo", NULL);
        } else {
            Patient *restored = createNode(rec.id, rec.name, rec.age, rec.gender,
                                           rec.department, rec.symptoms, rec.priority, rec.arrival_time);
            insertPriorityCDLL(restored);
            saveToFiles();
            char msg[160];
            snprintf(msg, sizeof(msg), "%s (Token #%d) returned to waiting queue", rec.name, rec.id);
            printStateJson(1, msg, NULL);
        }
    } else if (strcmp(cmd, "remove") == 0 && argc >= 3) {
        int id = atoi(argv[2]);
        if (deleteByIdCDLL(id)) {
            saveToFiles();
            char msg[120];
            snprintf(msg, sizeof(msg), "Token #%d removed from waiting queue", id);
            printStateJson(1, msg, NULL);
        } else {
            printStateJson(0, "Patient token not found", NULL);
        }
    } else if (strcmp(cmd, "update_priority") == 0 && argc >= 4) {
        int id = atoi(argv[2]);
        int prio = atoi(argv[3]);
        if (updatePriorityCDLL(id, prio)) {
            saveToFiles();
            char msg[120];
            snprintf(msg, sizeof(msg), "Updated triage level for Token #%d", id);
            printStateJson(1, msg, NULL);
        } else {
            printStateJson(0, "Unable to update patient triage level", NULL);
        }
    } else if (strcmp(cmd, "sort") == 0 && argc >= 3) {
        sortCDLL(argv[2]);
        saveToFiles();
        printStateJson(1, "Waiting list reordered", NULL);
    } else if (strcmp(cmd, "search") == 0 && argc >= 3) {
        printStateJson(1, "Search completed", argv[2]);
    } else if (strcmp(cmd, "reset") == 0) {
        seedDefaultData();
        printStateJson(1, "Sample hospital records restored", NULL);
    } else {
        printStateJson(0, "Unknown command", NULL);
    }

    freeCDLL();
    return 0;
}
