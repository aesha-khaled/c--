#include <iostream>
#include <fstream>
#include <string>
using namespace std;

const int DEFAULT_CREDITS = 3;
const int UPCOMING_N = 5;

struct Course;
struct Section;
struct Student;

struct StrNode     { string value; StrNode* next; };
struct CourseNode  { Course* course; CourseNode* next; };
struct SectionNode { Section* sec; SectionNode* next; };
struct StudentNode { Student* st; StudentNode* next; };
struct WaitNode    { Student* st; int requestTS; WaitNode* next; };

struct Course {
    string cid;
    int credits;
    CourseNode* prereqs;
    Course* next;
};

struct Section {
    string id;
    Course* course;
    int capacity, start, end;
    bool active;
    StudentNode* roster;
    int rosterSize;
    WaitNode* waitHead;
    int waitSize;
    Section* next;
};

struct Student {
    string sid, level;
    int rank;
    double gpa;
    int maxCredits, credits;
    StrNode* completed;
    SectionNode* schedule;
    Student* next;
};

struct Event {
    char type;
    int ts;
    string a, b, c;
    int cap, start, end;
    Event* next;
};

struct LogNode {
    int ts;
    string action, sid, sec, result, reason;
    bool promotion;
    LogNode* next;
};

Course* courses = nullptr;
Section* sections = nullptr;
Student* students = nullptr;
Event* qFront = nullptr;
LogNode* logHead = nullptr;
LogNode* logTail = nullptr;

int totalEnroll = 0, okCount = 0, waitCount = 0, rejCount = 0;
int levelReq[5], levelOk[5], levelWait[5], levelRej[5];
int swapReq = 0, swapOk = 0, swapRej = 0;
int promotions = 0, waitSum = 0, waitDone = 0;
int confTime = 0, confPrereq = 0, confCredits = 0, confDup = 0, confOther = 0;

Course* findCourse(string id) {
    for (Course* c = courses; c != nullptr; c = c->next)
        if (c->cid == id) return c;
    return nullptr;
}

Course* getCourse(string id) {
    Course* c = findCourse(id);
    if (c != nullptr) return c;
    c = new Course;
    c->cid = id;
    c->credits = DEFAULT_CREDITS;
    c->prereqs = nullptr;
    c->next = nullptr;
    if (courses == nullptr) courses = c;
    else {
        Course* p = courses;
        while (p->next != nullptr) p = p->next;
        p->next = c;
    }
    return c;
}

void addPrereq(Course* c, Course* p) {
    CourseNode* n = new CourseNode;
    n->course = p;
    n->next = c->prereqs;
    c->prereqs = n;
}

Section* findSection(string id) {
    for (Section* s = sections; s != nullptr; s = s->next)
        if (s->id == id) return s;
    return nullptr;
}

Section* addNewSection(string id, Course* c, int cap, int st, int en) {
    Section* s = new Section;
    s->id = id;
    s->course = c;
    s->capacity = cap;
    s->start = st;
    s->end = en;
    s->active = true;
    s->roster = nullptr;
    s->rosterSize = 0;
    s->waitHead = nullptr;
    s->waitSize = 0;
    s->next = nullptr;
    if (sections == nullptr) sections = s;
    else {
        Section* p = sections;
        while (p->next != nullptr) p = p->next;
        p->next = s;
    }
    return s;
}

bool sectionsOverlap(Section* a, Section* b) {
    return a->start < b->end && b->start < a->end;
}

bool sectionFull(Section* s) {
    return s->rosterSize >= s->capacity;
}

int levelRank(string l) {
    if (l == "Senior" || l == "senior") return 4;
    if (l == "Junior" || l == "junior") return 3;
    if (l == "Sophomore" || l == "sophomore") return 2;
    if (l == "Freshman" || l == "freshman") return 1;
    return 0;
}

string levelName(int rank) {
    if (rank == 4) return "Senior";
    if (rank == 3) return "Junior";
    if (rank == 2) return "Sophomore";
    return "Freshman";
}

Student* findStudent(string id) {
    for (Student* s = students; s != nullptr; s = s->next)
        if (s->sid == id) return s;
    return nullptr;
}

void addCompleted(Student* s, string cid) {
    StrNode* n = new StrNode;
    n->value = cid;
    n->next = s->completed;
    s->completed = n;
}

bool hasCompleted(Student* s, string cid) {
    for (StrNode* p = s->completed; p != nullptr; p = p->next)
        if (p->value == cid) return true;
    return false;
}

void addToSchedule(Student* st, Section* sec) {
    SectionNode* n = new SectionNode;
    n->sec = sec;
    n->next = nullptr;
    if (st->schedule == nullptr) st->schedule = n;
    else {
        SectionNode* p = st->schedule;
        while (p->next != nullptr) p = p->next;
        p->next = n;
    }
    st->credits += sec->course->credits;
}

void removeFromSchedule(Student* st, Section* sec) {
    SectionNode* prev = nullptr;
    for (SectionNode* p = st->schedule; p != nullptr; prev = p, p = p->next) {
        if (p->sec == sec) {
            if (prev == nullptr) st->schedule = p->next;
            else prev->next = p->next;
            delete p;
            st->credits -= sec->course->credits;
            return;
        }
    }
}

bool inRoster(Section* sec, Student* st) {
    for (StudentNode* p = sec->roster; p != nullptr; p = p->next)
        if (p->st == st) return true;
    return false;
}

void addToRoster(Section* sec, Student* st) {
    StudentNode* n = new StudentNode;
    n->st = st;
    n->next = nullptr;
    if (sec->roster == nullptr) sec->roster = n;
    else {
        StudentNode* p = sec->roster;
        while (p->next != nullptr) p = p->next;
        p->next = n;
    }
    sec->rosterSize++;
}

bool removeFromRoster(Section* sec, Student* st) {
    StudentNode* prev = nullptr;
    for (StudentNode* p = sec->roster; p != nullptr; prev = p, p = p->next) {
        if (p->st == st) {
            if (prev == nullptr) sec->roster = p->next;
            else prev->next = p->next;
            delete p;
            sec->rosterSize--;
            return true;
        }
    }
    return false;
}

bool inWait(Section* sec, Student* st) {
    for (WaitNode* p = sec->waitHead; p != nullptr; p = p->next)
        if (p->st == st) return true;
    return false;
}

void enqueueWait(Section* sec, Student* st, int ts) {
    WaitNode* n = new WaitNode;
    n->st = st;
    n->requestTS = ts;
    n->next = nullptr;
    WaitNode* prev = nullptr;
    WaitNode* cur = sec->waitHead;
    while (cur != nullptr) {
        bool newFirst = false;
        if (st->rank != cur->st->rank) newFirst = st->rank > cur->st->rank;
        else if (ts != cur->requestTS) newFirst = ts < cur->requestTS;
        else newFirst = st->gpa > cur->st->gpa;
        if (newFirst) break;
        prev = cur;
        cur = cur->next;
    }
    n->next = cur;
    if (prev == nullptr) sec->waitHead = n;
    else prev->next = n;
    sec->waitSize++;
}

bool removeFromWait(Section* sec, Student* st, int& requestTS) {
    WaitNode* prev = nullptr;
    for (WaitNode* p = sec->waitHead; p != nullptr; prev = p, p = p->next) {
        if (p->st == st) {
            requestTS = p->requestTS;
            if (prev == nullptr) sec->waitHead = p->next;
            else prev->next = p->next;
            delete p;
            sec->waitSize--;
            return true;
        }
    }
    return false;
}

Event* makeEvent(char type, int ts) {
    Event* e = new Event;
    e->type = type;
    e->ts = ts;
    e->cap = 0;
    e->start = 0;
    e->end = 0;
    e->next = nullptr;
    return e;
}

void enqueueEvent(Event* e) {
    if (qFront == nullptr || e->ts < qFront->ts) {
        e->next = qFront;
        qFront = e;
        return;
    }
    Event* p = qFront;
    while (p->next != nullptr && p->next->ts <= e->ts) p = p->next;
    e->next = p->next;
    p->next = e;
}

Event* dequeueEvent() {
    Event* e = qFront;
    if (e != nullptr) {
        qFront = e->next;
        e->next = nullptr;
    }
    return e;
}

void printEvent(Event* e) {
    cout << e->type << " " << e->ts << " ";
    if (e->type == 'E' || e->type == 'D') cout << e->a << " " << e->b;
    else if (e->type == 'O')
        cout << e->a << " " << e->b << " " << e->cap << " " << e->start << " " << e->end;
    else if (e->type == 'X') cout << e->a;
    else cout << e->a << " " << e->b << " " << e->c;
    cout << "\n";
}

void addLog(int ts, string action, string sid, string sec, string result,
            string reason, bool promo) {
    LogNode* n = new LogNode;
    n->ts = ts;
    n->action = action;
    n->sid = sid;
    n->sec = sec;
    n->result = result;
    n->reason = reason;
    n->promotion = promo;
    n->next = nullptr;
    if (logHead == nullptr) {
        logHead = n;
        logTail = n;
    } else {
        logTail->next = n;
        logTail = n;
    }
}

void printLogLine(LogNode* n, ostream& out) {
    out << n->ts << " " << n->action << " " << n->sid << " " << n->sec
        << " " << n->result;
    if (n->reason != "") out << " " << n->reason;
    out << "\n";
}

string validate(Student* st, Section* sec, Section* released) {
    for (SectionNode* p = st->schedule; p != nullptr; p = p->next) {
        if (p->sec == released) continue;
        if (p->sec->course == sec->course) return "Duplicate";
    }
    for (CourseNode* p = sec->course->prereqs; p != nullptr; p = p->next)
        if (!hasCompleted(st, p->course->cid)) return "Prereq";
    for (SectionNode* p = st->schedule; p != nullptr; p = p->next) {
        if (p->sec == released) continue;
        if (sectionsOverlap(p->sec, sec)) return "Time";
    }
    int cr = st->credits + sec->course->credits;
    if (released != nullptr) cr = cr - released->course->credits;
    if (cr > st->maxCredits) return "Credits";
    return "";
}

void countConflict(string reason) {
    if (reason == "Time") confTime++;
    else if (reason == "Prereq") confPrereq++;
    else if (reason == "Credits") confCredits++;
    else if (reason == "Duplicate") confDup++;
    else confOther++;
}

void promote(Section* sec, int ts) {
    if (!sec->active) return;
    while (!sectionFull(sec)) {
        Student* pick = nullptr;
        int reqTS = 0;
        for (WaitNode* p = sec->waitHead; p != nullptr; p = p->next) {
            if (validate(p->st, sec, nullptr) == "") {
                pick = p->st;
                reqTS = p->requestTS;
                break;
            }
        }
        if (pick == nullptr) break;
        int dummy;
        removeFromWait(sec, pick, dummy);
        addToRoster(sec, pick);
        addToSchedule(pick, sec);
        promotions++;
        waitSum = waitSum + (ts - reqTS);
        waitDone++;
        addLog(ts, "Promote", pick->sid, sec->id, "OK", "", true);
    }
}

void doEnroll(int ts, string sid, string secId) {
    totalEnroll++;
    Student* st = findStudent(sid);
    Section* sec = findSection(secId);
    int lv = 0;
    if (st != nullptr) lv = st->rank;
    levelReq[lv]++;

    string reason = "";
    if (st == nullptr) reason = "UnknownStudent";
    else if (sec == nullptr) reason = "UnknownSection";
    else if (!sec->active) reason = "Closed";
    else if (inWait(sec, st)) reason = "Duplicate";
    else reason = validate(st, sec, nullptr);

    if (reason != "") {
        rejCount++;
        levelRej[lv]++;
        countConflict(reason);
        addLog(ts, "Enroll", sid, secId, "Rejected", reason, false);
    } else if (!sectionFull(sec)) {
        addToRoster(sec, st);
        addToSchedule(st, sec);
        okCount++;
        levelOk[lv]++;
        addLog(ts, "Enroll", sid, secId, "OK", "", false);
    } else {
        enqueueWait(sec, st, ts);
        waitCount++;
        levelWait[lv]++;
        addLog(ts, "Enroll", sid, secId, "Waitlisted", "", false);
    }
}

void doDrop(int ts, string sid, string secId) {
    Student* st = findStudent(sid);
    Section* sec = findSection(secId);
    if (st == nullptr || sec == nullptr) {
        addLog(ts, "Drop", sid, secId, "Rejected", "Unknown", false);
        confOther++;
        return;
    }
    if (inRoster(sec, st)) {
        removeFromRoster(sec, st);
        removeFromSchedule(st, sec);
        addLog(ts, "Drop", sid, secId, "OK", "", false);
        promote(sec, ts);
    } else {
        int dummy;
        if (removeFromWait(sec, st, dummy))
            addLog(ts, "Drop", sid, secId, "OK", "RemovedFromWaitlist", false);
        else {
            addLog(ts, "Drop", sid, secId, "Rejected", "NotEnrolled", false);
            confOther++;
        }
    }
}

void doOpen(int ts, string secId, string cid, int cap, int st, int en) {
    Section* sec = findSection(secId);
    if (sec == nullptr) {
        sec = addNewSection(secId, getCourse(cid), cap, st, en);
        addLog(ts, "Open", "-", secId, "OK", "", false);
    } else if (!sec->active) {
        sec->active = true;
        sec->course = getCourse(cid);
        sec->capacity = cap;
        sec->start = st;
        sec->end = en;
        addLog(ts, "Open", "-", secId, "OK", "Reopened", false);
    } else if (cap > sec->capacity) {
        sec->capacity = cap;
        addLog(ts, "Open", "-", secId, "OK", "Expanded", false);
    } else {
        addLog(ts, "Open", "-", secId, "Rejected", "AlreadyOpen", false);
        confOther++;
        return;
    }
    promote(sec, ts);
}

void doClose(int ts, string secId) {
    Section* sec = findSection(secId);
    if (sec == nullptr || !sec->active) {
        if (sec == nullptr) addLog(ts, "Close", "-", secId, "Rejected", "UnknownSection", false);
        else addLog(ts, "Close", "-", secId, "Rejected", "AlreadyClosed", false);
        confOther++;
        return;
    }
    addLog(ts, "Close", "-", secId, "OK", "", false);
    while (sec->roster != nullptr) {
        Student* st = sec->roster->st;
        removeFromRoster(sec, st);
        removeFromSchedule(st, sec);
        addLog(ts, "Close", st->sid, secId, "OK", "Dropped", false);
    }
    while (sec->waitHead != nullptr) {
        Student* st = sec->waitHead->st;
        int dummy;
        removeFromWait(sec, st, dummy);
        addLog(ts, "Close", st->sid, secId, "OK", "RemovedFromWaitlist", false);
    }
    sec->active = false;
}

void doSwap(int ts, string sid, string from, string to) {
    swapReq++;
    string label = from + "->" + to;
    Student* st = findStudent(sid);
    Section* a = findSection(from);
    Section* b = findSection(to);

    string reason = "";
    if (st == nullptr || a == nullptr || b == nullptr) reason = "Unknown";
    else if (!inRoster(a, st)) reason = "NotEnrolled";
    else if (a == b) reason = "SameSection";
    else if (!b->active) reason = "Closed";
    else {
        reason = validate(st, b, a);
        if (reason == "" && sectionFull(b)) reason = "Full";
    }
    if (reason != "") {
        swapRej++;
        countConflict(reason);
        addLog(ts, "Swap", sid, label, "Rejected", reason, false);
        return;
    }
    removeFromRoster(a, st);
    removeFromSchedule(st, a);
    addToRoster(b, st);
    addToSchedule(st, b);
    swapOk++;
    addLog(ts, "Swap", sid, label, "OK", "", false);
    promote(a, ts);
}

void executeEvent(Event* e) {
    if (e->type == 'E') doEnroll(e->ts, e->a, e->b);
    else if (e->type == 'D') doDrop(e->ts, e->a, e->b);
    else if (e->type == 'O') doOpen(e->ts, e->a, e->b, e->cap, e->start, e->end);
    else if (e->type == 'X') doClose(e->ts, e->a);
    else doSwap(e->ts, e->a, e->b, e->c);
}

string readWord(string prompt) {
    string w;
    cout << prompt;
    cin >> w;
    cin.ignore(1000, '\n');
    return w;
}

int readInt(string prompt, int minValue) {
    int v;
    while (true) {
        cout << prompt;
        cin >> v;
        if (cin.eof()) return minValue;
        if (cin.fail()) {
            cin.clear();
            cin.ignore(1000, '\n');
            cout << "  Please enter a whole number.\n";
        } else {
            cin.ignore(1000, '\n');
            if (v >= minValue) return v;
            cout << "  The number must be at least " << minValue << ".\n";
        }
    }
}

double readGpa(string prompt) {
    double v;
    while (true) {
        cout << prompt;
        cin >> v;
        if (cin.eof()) return 0;
        if (cin.fail()) {
            cin.clear();
            cin.ignore(1000, '\n');
            cout << "  Please enter a number between 0 and 4.\n";
        } else {
            cin.ignore(1000, '\n');
            if (v >= 0 && v <= 4) return v;
            cout << "  The GPA must be between 0 and 4.\n";
        }
    }
}

void inputData() {
    cout << "===== PREREQUISITES =====\n";
    int P = readInt("Number of prerequisite pairs (0 if none): ", 0);
    for (int i = 1; i <= P; i++) {
        cout << "Pair " << i << ":\n";
        string u = readWord("  Prerequisite course ID: ");
        string v = readWord("  Course that requires it: ");
        addPrereq(getCourse(v), getCourse(u));
    }

    cout << "\n===== SECTIONS =====\n";
    int CS = readInt("Number of sections: ", 0);
    for (int i = 1; i <= CS; i++) {
        cout << "Section " << i << ":\n";
        string id = readWord("  Section ID: ");
        while (findSection(id) != nullptr && !cin.eof()) {
            cout << "  This section ID already exists.\n";
            id = readWord("  Section ID: ");
        }
        string cid = readWord("  Course ID: ");
        int cap = readInt("  Capacity (seats): ", 1);
        int st = readInt("  Start time (number): ", 0);
        int en = readInt("  End time (number, after start): ", st + 1);
        addNewSection(id, getCourse(cid), cap, st, en);
    }

    cout << "\n===== STUDENTS =====\n";
    int S = readInt("Number of students: ", 0);
    Student* lastStudent = nullptr;
    for (int i = 1; i <= S; i++) {
        cout << "Student " << i << ":\n";
        string id = readWord("  Student ID: ");
        while (findStudent(id) != nullptr && !cin.eof()) {
            cout << "  This student ID already exists.\n";
            id = readWord("  Student ID: ");
        }
        string level = readWord("  Level (Senior/Junior/Sophomore/Freshman): ");
        while (levelRank(level) == 0 && !cin.eof()) {
            cout << "  Level must be Senior, Junior, Sophomore or Freshman.\n";
            level = readWord("  Level (Senior/Junior/Sophomore/Freshman): ");
        }
        Student* s = new Student;
        s->sid = id;
        s->rank = levelRank(level);
        if (s->rank == 0) s->rank = 1;
        s->level = levelName(s->rank);
        s->gpa = readGpa("  GPA (0 - 4): ");
        s->maxCredits = readInt("  Maximum credit limit: ", 1);
        s->credits = 0;
        s->completed = nullptr;
        s->schedule = nullptr;
        s->next = nullptr;
        int k = readInt("  Number of completed courses (0 if none): ", 0);
        for (int j = 1; j <= k; j++) {
            cout << "    Completed course " << j;
            string cid = readWord(" ID: ");
            addCompleted(s, cid);
            getCourse(cid);
        }
        if (lastStudent == nullptr) students = s;
        else lastStudent->next = s;
        lastStudent = s;
    }

    cout << "\n===== EVENTS =====\n";
    cout << "Event types:  E = enroll   D = drop   O = open section   X = close section   S = swap\n";
    int M = readInt("Number of events: ", 0);
    for (int i = 1; i <= M; i++) {
        cout << "Event " << i << ":\n";
        string code = readWord("  Type (E / D / O / X / S): ");
        while (!(code == "E" || code == "e" || code == "D" || code == "d" ||
                 code == "O" || code == "o" || code == "X" || code == "x" ||
                 code == "S" || code == "s") && !cin.eof()) {
            cout << "  Type must be E, D, O, X or S.\n";
            code = readWord("  Type (E / D / O / X / S): ");
        }
        int ts = readInt("  Timestep (1 or more): ", 1);
        Event* e = nullptr;
        if (code == "E" || code == "e" || code == "D" || code == "d") {
            if (code == "E" || code == "e") e = makeEvent('E', ts);
            else e = makeEvent('D', ts);
            e->a = readWord("  Student ID: ");
            e->b = readWord("  Section ID: ");
        } else if (code == "O" || code == "o") {
            e = makeEvent('O', ts);
            e->a = readWord("  New section ID: ");
            e->b = readWord("  Course ID: ");
            e->cap = readInt("  Capacity (seats): ", 1);
            e->start = readInt("  Start time (number): ", 0);
            e->end = readInt("  End time (number, after start): ", e->start + 1);
        } else if (code == "X" || code == "x") {
            e = makeEvent('X', ts);
            e->a = readWord("  Section ID to close: ");
        } else {
            e = makeEvent('S', ts);
            e->a = readWord("  Student ID: ");
            e->b = readWord("  Swap FROM section ID: ");
            e->c = readWord("  Swap TO section ID: ");
        }
        enqueueEvent(e);
    }
}

void waitKey() {
    cout << "\n-- Press Enter to advance to the next timestep --";
    cin.ignore(1000, '\n');
    cout << "\n";
}

void showSnapshot(int ts, LogNode* firstOfStep) {
    cout << "==================== TIMESTEP " << ts << " ====================\n";
    cout << "Events executed:\n";
    for (LogNode* n = firstOfStep; n != nullptr; n = n->next) {
        cout << "  ";
        printLogLine(n, cout);
    }
    cout << "Promotions executed this timestep:\n";
    bool any = false;
    for (LogNode* n = firstOfStep; n != nullptr; n = n->next) {
        if (n->promotion) {
            cout << "  >>> " << n->sid << " promoted into " << n->sec << "\n";
            any = true;
        }
    }
    if (!any) cout << "  (none)\n";

    cout << "Section snapshot:\n";
    for (Section* s = sections; s != nullptr; s = s->next) {
        cout << "  " << s->id << " [" << s->course->cid << "] roster "
             << s->rosterSize << "/" << s->capacity << "  waitlist " << s->waitSize;
        if (s->waitHead != nullptr)
            cout << " (head: " << s->waitHead->st->sid << ", " << s->waitHead->st->level << ")";
        if (!s->active) cout << "  [CLOSED]";
        cout << "\n";
    }
    cout << "Student snapshot:\n";
    for (Student* st = students; st != nullptr; st = st->next) {
        cout << "  " << st->sid << " credits " << st->credits << "/" << st->maxCredits
             << "  schedule:";
        if (st->schedule == nullptr) cout << " -";
        for (SectionNode* p = st->schedule; p != nullptr; p = p->next)
            cout << " " << p->sec->id << "[" << p->sec->start << "-" << p->sec->end << "]";
        cout << "\n";
    }
    cout << "Upcoming events:\n";
    int shown = 0;
    for (Event* e = qFront; e != nullptr && shown < UPCOMING_N; e = e->next, shown++) {
        cout << "  ";
        printEvent(e);
    }
    if (shown == 0) cout << "  (queue is empty)\n";
}

void runSimulation() {
    while (qFront != nullptr) {
        int clock = qFront->ts;
        LogNode* before = logTail;
        while (qFront != nullptr && qFront->ts == clock) {
            Event* e = dequeueEvent();
            executeEvent(e);
            delete e;
        }
        LogNode* first = logHead;
        if (before != nullptr) first = before->next;
        showSnapshot(clock, first);
        waitKey();
    }
}

void printTwoDecimals(int numer, int denom, ostream& out) {
    if (denom == 0) {
        out << "0.00";
        return;
    }
    int v = numer * 100 / denom;
    out << v / 100 << ".";
    if (v % 100 < 10) out << "0";
    out << v % 100;
}

void printSummary(ostream& out) {
    string names[5] = { "Unknown", "Freshman", "Sophomore", "Junior", "Senior" };

    out << "================ FULL LOG ================\n";
    for (LogNode* n = logHead; n != nullptr; n = n->next) printLogLine(n, out);

    out << "\n================ SUMMARY ================\n";
    out << "Request Outcomes (enroll requests):\n";
    out << "  Total     : " << totalEnroll << "\n";
    out << "  Accepted  : " << okCount << "\n";
    out << "  Waitlisted: " << waitCount << "\n";
    out << "  Rejected  : " << rejCount << "\n";
    out << "  Swap requests: " << swapReq << " (OK " << swapOk << ", Rejected " << swapRej << ")\n";

    out << "Waitlist Latency & Churn:\n";
    if (waitDone > 0) {
        out << "  Average time-to-enroll: ";
        printTwoDecimals(waitSum, waitDone, out);
        out << " timesteps (" << waitDone << " promoted)\n";
    } else {
        out << "  Average time-to-enroll: N/A (no promotions)\n";
    }
    out << "  Total promotions (churn): " << promotions << "\n";

    out << "Section Utilization:\n";
    for (Section* s = sections; s != nullptr; s = s->next) {
        out << "  " << s->id << ": " << s->rosterSize << "/" << s->capacity << " = ";
        printTwoDecimals(s->rosterSize * 100, s->capacity, out);
        out << "%";
        if (!s->active) out << "  [closed]";
        out << "\n";
    }

    out << "Fairness (acceptance rate by level):\n";
    for (int r = 4; r >= 0; r--) {
        if (r == 0 && levelReq[0] == 0) continue;
        out << "  " << names[r] << ": " << levelOk[r] << "/" << levelReq[r] << " OK = ";
        printTwoDecimals(levelOk[r] * 100, levelReq[r], out);
        out << "%  (waitlisted " << levelWait[r] << ", rejected " << levelRej[r] << ")\n";
    }

    out << "Conflicts prevented:\n";
    out << "  Time: " << confTime << "   Prereq: " << confPrereq
        << "   Credits: " << confCredits << "\n";
    out << "  Other (Duplicate/Closed/Full/Unknown...): " << (confDup + confOther)
        << "  [Duplicate " << confDup << "]\n";
}

void searchMenu() {
    int choice = -1;
    while (choice != 0) {
        cout << "\n--- Search menu ---\n";
        cout << "1) Student by ID\n2) Section by ID\n3) Log entries by student or section ID\n0) Exit\n";
        choice = readInt("Choice: ", 0);
        if (choice == 0 || cin.eof()) return;
        string key = readWord("Enter ID: ");
        if (choice == 1) {
            Student* s = findStudent(key);
            if (s == nullptr) {
                cout << "Student not found.\n";
                continue;
            }
            cout << s->sid << " " << s->level << " GPA " << s->gpa << " credits "
                 << s->credits << "/" << s->maxCredits << "\n  schedule:";
            if (s->schedule == nullptr) cout << " -";
            for (SectionNode* p = s->schedule; p != nullptr; p = p->next)
                cout << " " << p->sec->id << "[" << p->sec->start << "-" << p->sec->end << "]";
            cout << "\n  completed:";
            for (StrNode* c = s->completed; c != nullptr; c = c->next) cout << " " << c->value;
            cout << "\n";
        } else if (choice == 2) {
            Section* s = findSection(key);
            if (s == nullptr) {
                cout << "Section not found.\n";
                continue;
            }
            cout << s->id << " (" << s->course->cid << ") " << s->rosterSize << "/" << s->capacity;
            if (!s->active) cout << " [closed]";
            cout << "\n  roster:";
            for (StudentNode* p = s->roster; p != nullptr; p = p->next) cout << " " << p->st->sid;
            cout << "\n  waitlist (best first):";
            for (WaitNode* p = s->waitHead; p != nullptr; p = p->next)
                cout << " " << p->st->sid << "(" << p->st->level << ",ts" << p->requestTS << ")";
            cout << "\n";
        } else if (choice == 3) {
            int found = 0;
            for (LogNode* n = logHead; n != nullptr; n = n->next) {
                if (n->sid == key || n->sec == key) {
                    printLogLine(n, cout);
                    found++;
                }
            }
            if (found == 0) cout << "No log entries found.\n";
        }
    }
}

int main() {
    for (int i = 0; i < 5; i++) {
        levelReq[i] = 0;
        levelOk[i] = 0;
        levelWait[i] = 0;
        levelRej[i] = 0;
    }
    inputData();
    string outName = readWord("Output file name for the results (e.g. output.txt): ");
    cout << "\n";
    runSimulation();
    printSummary(cout);
    ofstream outFile(outName.c_str());
    if (outFile) {
        printSummary(outFile);
        outFile.close();
        cout << "\nResults saved to \"" << outName << "\".\n";
    } else {
        cout << "\nCould not create the output file \"" << outName << "\".\n";
    }
    searchMenu();
    return 0;
}