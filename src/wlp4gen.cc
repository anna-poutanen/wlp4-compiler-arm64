#include <cctype>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// one node of the parse tree
struct Node {
    bool isTerminal;      // token or nonterminal
    string kind;          // token kind (ID, NUM...) or the lhs of the rule (expr, term...)
    string lexeme;        // only for tokens
    vector<string> rhs;   // only for nonterminals
    string rule;          // whole rule as a string, ex. "expr expr PLUS term"
    string type;          // long / long* / empty if there's no type on the line
    vector<Node*> children;

    // filled in by getConstant so each node only gets worked out once
    bool constantChecked = false;
    bool isConstant = false;
    long long constantValue = 0;
};

// makes a node out of one line of the .wlp4ti input (no children yet)
Node* makeNode(const string& line) {
    // split the line up into words
    vector<string> words;
    istringstream in(line);
    string word;
    while (in >> word) {
        words.push_back(word);
    }

    Node* node = new Node();

    // some lines end with " : long" or " : long*", save the type and chop it off
    if (words.size() >= 3 && words[words.size() - 2] == ":") {
        node->type = words[words.size() - 1];
        words.pop_back();
        words.pop_back();
    }

    node->kind = words[0];

    // tokens are all caps and nonterminals are lowercase so just check the first letter
    node->isTerminal = isupper(words[0][0]);

    if (node->isTerminal) {
        if (words.size() > 1) {
            node->lexeme = words[1];
        }
    } else {
        // .EMPTY means no children
        for (int i = 1; i < (int)words.size(); i++) {
            if (words[i] != ".EMPTY") {
                node->rhs.push_back(words[i]);
            }
        }

        node->rule = node->kind;
        if (node->rhs.empty()) {
            node->rule += " .EMPTY";
        }
        for (int i = 0; i < (int)node->rhs.size(); i++) {
            node->rule += " " + node->rhs[i];
        }
    }
    return node;
}

// reads the tree from stdin. input is preorder so each node is followed by its
// children. in A7 this was recursive, but a program with thousands of
// statements makes the tree thousands of levels deep, so now it keeps its own
// stack of nodes that are still waiting for children
Node* readTree() {
    Node* root = nullptr;
    vector<Node*> waiting;
    string line;

    while (getline(cin, line)) {
        if (line.find_first_not_of(" \t\r") == string::npos) {
            continue;   // blank line
        }

        Node* node = makeNode(line);
        if (root == nullptr) {
            root = node;
        } else {
            waiting.back()->children.push_back(node);
        }
        if (!node->rhs.empty()) {
            waiting.push_back(node);
        }

        // take off every node that has all its children now
        while (!waiting.empty() && waiting.back()->children.size() == waiting.back()->rhs.size()) {
            waiting.pop_back();
        }
        if (waiting.empty()) {
            break;   // whole tree is done
        }
    }
    return root;
}

// ---------------- helpers for the tree ----------------

// statements -> statements statement is left recursive, so walk down the left
// side to collect them, then flip the list so they're in program order
vector<Node*> statementList(Node* node) {
    vector<Node*> backwards;
    while (node->rule == "statements statements statement") {
        backwards.push_back(node->children[1]);
        node = node->children[0];
    }
    vector<Node*> result;
    for (int i = (int)backwards.size() - 1; i >= 0; i--) {
        result.push_back(backwards[i]);
    }
    return result;
}

// same thing for dcls. gives back the "dcls dcls dcl BECOMES NUM/NULL SEMI" nodes
vector<Node*> dclsList(Node* node) {
    vector<Node*> backwards;
    while (node->rule != "dcls .EMPTY") {
        backwards.push_back(node);
        node = node->children[0];
    }
    vector<Node*> result;
    for (int i = (int)backwards.size() - 1; i >= 0; i--) {
        result.push_back(backwards[i]);
    }
    return result;
}

// the dcl nodes for a procedure's parameters
vector<Node*> paramList(Node* paramsNode) {
    vector<Node*> result;
    if (paramsNode->rule == "params .EMPTY") {
        return result;
    }
    Node* node = paramsNode->children[0];   // paramlist
    while (true) {
        result.push_back(node->children[0]);   // dcl
        if (node->rule == "paramlist dcl COMMA paramlist") {
            node = node->children[2];
        } else {
            break;
        }
    }
    return result;
}

// the expr nodes for the arguments of a call
vector<Node*> argList(Node* callNode) {
    vector<Node*> result;
    if (callNode->rule != "factor ID LPAREN arglist RPAREN") {
        return result;
    }
    Node* node = callNode->children[2];   // arglist
    while (true) {
        result.push_back(node->children[0]);
        if (node->rule == "arglist expr COMMA arglist") {
            node = node->children[2];
        } else {
            break;
        }
    }
    return result;
}

bool isPointer(Node* node) {
    return node->type == "long*";
}

// skips the rules that don't do anything (expr -> term, term -> factor, brackets)
Node* skipWrappers(Node* node) {
    while (true) {
        if (node->rule == "expr term" || node->rule == "term factor") {
            node = node->children[0];
        } else if (node->rule == "factor LPAREN expr RPAREN") {
            node = node->children[1];
        } else {
            return node;
        }
    }
}

// lvalue -> ( lvalue ), skip the brackets
Node* skipLvalueBrackets(Node* node) {
    while (node->rule == "lvalue LPAREN lvalue RPAREN") {
        node = node->children[1];
    }
    return node;
}

bool isBinaryOp(Node* node) {
    string rule = node->rule;
    return rule == "expr expr PLUS term" || rule == "expr expr MINUS term" ||
           rule == "term term STAR factor" || rule == "term term SLASH factor" ||
           rule == "term term PCT factor";
}

// frees every node in the tree (marmoset checks for memory leaks). in A7 this
// was a recursive destructor, but a really deep tree could run out of stack
// that way, so this uses a stack of nodes like readTree
void deleteTree(Node* root) {
    vector<Node*> stack;
    stack.push_back(root);
    while (!stack.empty()) {
        Node* node = stack.back();
        stack.pop_back();
        for (int i = 0; i < (int)node->children.size(); i++) {
            stack.push_back(node->children[i]);
        }
        delete node;
    }
}

// is there a token of this kind anywhere in the tree? (uses a stack instead of
// recursion for the same reason as readTree)
bool containsKind(Node* root, const string& kind) {
    vector<Node*> stack;
    stack.push_back(root);
    while (!stack.empty()) {
        Node* node = stack.back();
        stack.pop_back();
        if (node->kind == kind) {
            return true;
        }
        for (int i = 0; i < (int)node->children.size(); i++) {
            stack.push_back(node->children[i]);
        }
    }
    return false;
}

// turns a NUM lexeme into a number (done by hand so a huge number just wraps
// around instead of crashing like stoll would)
long long parseNumber(const string& digits) {
    unsigned long long value = 0;
    for (int i = 0; i < (int)digits.size(); i++) {
        value = value * 10 + (digits[i] - '0');
    }
    return (long long)value;
}

// if an expression is only numbers (like 2 * 3 + 1), work out the value now
// instead of making the program do it. uses unsigned math so overflow wraps
// around the same way it does on the machine. dividing by 0 is left for the
// program to do, and pointers never count as numbers
bool getConstant(Node* node, long long& value) {
    if (node->constantChecked) {
        value = node->constantValue;
        return node->isConstant;
    }

    bool found = false;
    long long result = 0;
    string rule = node->rule;

    if (rule == "expr term" || rule == "term factor") {
        found = getConstant(node->children[0], result);
    } else if (rule == "factor LPAREN expr RPAREN") {
        found = getConstant(node->children[1], result);
    } else if (rule == "factor NUM") {
        found = true;
        result = parseNumber(node->children[0]->lexeme);
    } else if (isBinaryOp(node) && !isPointer(node->children[0]) && !isPointer(node->children[2])) {
        long long a = 0;
        long long b = 0;
        if (getConstant(node->children[0], a) && getConstant(node->children[2], b)) {
            unsigned long long ua = a;
            unsigned long long ub = b;
            string op = node->children[1]->kind;
            if (op == "PLUS") {
                found = true;
                result = (long long)(ua + ub);
            } else if (op == "MINUS") {
                found = true;
                result = (long long)(ua - ub);
            } else if (op == "STAR") {
                found = true;
                result = (long long)(ua * ub);
            } else if (op == "SLASH" && b != 0) {
                found = true;
                if (b == -1) {
                    result = (long long)(0 - ua);   // smallest number / -1 overflows in C++
                } else {
                    result = a / b;
                }
            } else if (op == "PCT" && b != 0) {
                found = true;
                if (b == -1) {
                    result = 0;
                } else {
                    result = a % b;
                }
            }
        }
    }

    node->constantChecked = true;
    node->isConstant = found;
    node->constantValue = result;
    value = result;
    return found;
}

// ---------------- stuff for printing assembly ----------------

// offset of each variable from x29 (the frame pointer) in the current procedure
map<string, int> variableOffset;

// variables in the current procedure that get their address taken with &.
// a procedure we call could change those through the pointer
map<string, bool> addressTaken;

// so every label is unique
int labelCounter = 0;

// I/O address, read from +0 and write to +8
const string IO_ADDRESS = "0xc000000000010000";

// NULL is -65536, which is way outside of memory so using it crashes
const string NULL_VALUE = "-65536";

// how many bytes of code have been printed so far (labels and .import don't
// take up any space, .8byte takes 8, everything else is a 4 byte instruction)
int bytesEmitted = 0;

void emit(const string& line) {
    cout << line << "\n";
    if (line[line.size() - 1] == ':' || line.find(".import") != string::npos) {
        return;
    }
    if (line.find(".8byte") != string::npos) {
        bytesEmitted += 8;
    } else {
        bytesEmitted += 4;
    }
}

string newLabel(const string& name) {
    string label = name + to_string(labelCounter);
    labelCounter++;
    return label;
}

// put a 64 bit value in a register. instructions are only 32 bits so the value
// goes right after the ldr and the b 12 jumps over it. value can be a label too
void loadConstant(const string& reg, const string& value) {
    emit("    ldr " + reg + ", 8");
    emit("    b 12");
    emit("    .8byte " + value);
}

// same thing for a number we already worked out. a few small numbers can be
// made out of x8 (which is always 8) in one instruction instead of two, like
// the starter code does with udiv x3, x8, x8
void loadNumber(const string& reg, long long value) {
    if (value == 0) {
        emit("    sub " + reg + ", " + reg + ", " + reg);
    } else if (value == 1) {
        emit("    udiv " + reg + ", x8, x8");   // 8 / 8
    } else if (value == 8) {
        emit("    add " + reg + ", x8, xzr");
    } else if (value == 16) {
        emit("    add " + reg + ", x8, x8");
    } else {
        loadConstant(reg, to_string(value));
    }
}

// x8 is always 8
void push(const string& reg) {
    emit("    stur " + reg + ", [sp, -8]");
    emit("    sub sp, sp, x8");
}

void pop(const string& reg) {
    emit("    add sp, sp, x8");
    emit("    ldur " + reg + ", [sp, -8]");
}

// ldur/stur only take offsets from -256 to 255, so if there are lots of
// variables the offset doesn't fit and we have to compute the address in x9
bool offsetFits(int offset) {
    return offset >= -256 && offset <= 255;
}

// load a variable into reg
void loadVariable(const string& reg, const string& name) {
    int offset = variableOffset[name];
    if (offsetFits(offset)) {
        emit("    ldur " + reg + ", [x29, " + to_string(offset) + "]");
    } else {
        loadConstant("x9", to_string(offset));
        emit("    add x9, x29, x9");
        emit("    ldur " + reg + ", [x9, 0]");
    }
}

// store reg into a variable
void storeVariable(const string& reg, const string& name) {
    int offset = variableOffset[name];
    if (offsetFits(offset)) {
        emit("    stur " + reg + ", [x29, " + to_string(offset) + "]");
    } else {
        loadConstant("x9", to_string(offset));
        emit("    add x9, x29, x9");
        emit("    stur " + reg + ", [x9, 0]");
    }
}

// ---------------- code generation ----------------

// a "simple" expression is a number, a variable or NULL. those can be loaded
// straight into any register, so we don't need to push and pop around them
bool isSimple(Node* node) {
    long long value = 0;
    if (getConstant(node, value)) {
        return true;
    }
    Node* core = skipWrappers(node);
    return core->rule == "factor ID" || core->rule == "factor NULL";
}

// load a simple expression into reg
void loadSimple(const string& reg, Node* node) {
    long long value = 0;
    if (getConstant(node, value)) {
        loadNumber(reg, value);
        return;
    }
    Node* core = skipWrappers(node);
    if (core->rule == "factor ID") {
        loadVariable(reg, core->children[0]->lexeme);
    } else {
        loadConstant(reg, NULL_VALUE);
    }
}

// does working out this expression call a procedure (or new)? a call can
// change any register, so then we can't keep things in registers across it.
// (uses a stack instead of recursion like containsKind)
bool hasCall(Node* root) {
    vector<Node*> stack;
    stack.push_back(root);
    while (!stack.empty()) {
        Node* node = stack.back();
        stack.pop_back();
        if (node->rule == "factor ID LPAREN RPAREN" || node->rule == "factor ID LPAREN arglist RPAREN" ||
            node->kind == "NEW") {
            return true;
        }
        for (int i = 0; i < (int)node->children.size(); i++) {
            stack.push_back(node->children[i]);
        }
    }
    return false;
}

// how many nodes are in a subtree (stack instead of recursion again). used to
// guess how much code something will turn into
int countNodes(Node* root) {
    int count = 0;
    vector<Node*> stack;
    stack.push_back(root);
    while (!stack.empty()) {
        Node* node = stack.back();
        stack.pop_back();
        count++;
        for (int i = 0; i < (int)node->children.size(); i++) {
            stack.push_back(node->children[i]);
        }
    }
    return count;
}

// spare registers for holding on to a value while something else gets worked
// out, instead of pushing it. they get used like a stack: the first one in use
// is x11, then x12, and so on. only allowed when the something else doesn't
// call anything (see hasCall)
const int NUM_SPARES = 5;
const string SPARE_REGS[NUM_SPARES] = {"x11", "x12", "x13", "x14", "x15"};
int sparesInUse = 0;

// is it ok to work out this simple expression after something else instead
// of before? numbers and NULL always are. a variable is too, unless its
// address was taken, because then a procedure could change it in between
bool canLoadLater(Node* node) {
    Node* core = skipWrappers(node);
    if (core->rule == "factor ID") {
        return !addressTaken[core->children[0]->lexeme];
    }
    return true;
}

void genExpr(Node* node);

// works out the left side and the right side of a binary operator or a
// comparison. afterwards leftReg and rightReg say where they ended up
void genBothSides(Node* left, Node* right, string& leftReg, string& rightReg) {
    if (isSimple(right)) {
        // no need to save the left side, the right side just gets loaded into x1
        genExpr(left);
        loadSimple("x1", right);
        leftReg = "x0";
        rightReg = "x1";
    } else if (isSimple(left) && canLoadLater(left)) {
        // same idea the other way around: do the right side first, then load
        // the left side into x1 (it comes out the same since nothing on the
        // right can change it)
        genExpr(right);
        loadSimple("x1", left);
        leftReg = "x1";
        rightReg = "x0";
    } else if (sparesInUse < NUM_SPARES && !hasCall(right)) {
        // the right side needs x0 too, so keep the left side in a spare register
        genExpr(left);
        string spare = SPARE_REGS[sparesInUse];
        sparesInUse++;
        emit("    add " + spare + ", x0, xzr");
        genExpr(right);
        sparesInUse--;
        leftReg = spare;
        rightReg = "x0";
    } else {
        // the right side calls something (or we ran out of spares), so push
        // the left side on the stack while doing it
        genExpr(left);
        push("x0");
        genExpr(right);
        pop("x1");
        leftReg = "x1";
        rightReg = "x0";
    }
}

// expr PLUS term, expr MINUS term, term STAR factor, term SLASH factor, term PCT factor
void genBinary(Node* node) {
    Node* left = node->children[0];
    Node* right = node->children[2];
    string op = node->children[1]->kind;

    string a;   // register with the left side
    string b;   // register with the right side
    genBothSides(left, right, a, b);

    if (op == "PLUS") {
        if (isPointer(left)) {
            // pointer + number: the number counts 8 byte words
            emit("    mul x2, " + b + ", x8");
            emit("    add x0, " + a + ", x2");
        } else if (isPointer(right)) {
            // number + pointer
            emit("    mul x2, " + a + ", x8");
            emit("    add x0, x2, " + b);
        } else {
            emit("    add x0, " + a + ", " + b);
        }
    } else if (op == "MINUS") {
        if (isPointer(left) && isPointer(right)) {
            // pointer - pointer = how many words apart they are
            emit("    sub x0, " + a + ", " + b);
            emit("    sdiv x0, x0, x8");
        } else if (isPointer(left)) {
            emit("    mul x2, " + b + ", x8");
            emit("    sub x0, " + a + ", x2");
        } else {
            emit("    sub x0, " + a + ", " + b);
        }
    } else if (op == "STAR") {
        emit("    mul x0, " + a + ", " + b);
    } else if (op == "SLASH") {
        emit("    sdiv x0, " + a + ", " + b);
    } else {
        // no mod instruction so do a % b = a - (a / b) * b
        emit("    sdiv x2, " + a + ", " + b);
        emit("    mul x2, x2, " + b);
        emit("    sub x0, " + a + ", x2");
    }
}

// for *(p + 3) we don't need to add: work out p and then use 3 * 8 = 24 as
// the offset in the ldur/stur. gives back the part to work out (p) and sets
// offset. ldur/stur offsets only go from -256 to 255, so this only works for
// small numbers. anything else gives back the whole thing with offset 0
Node* splitOffset(Node* address, int& offset) {
    Node* core = skipWrappers(address);
    long long value = 0;
    if (core->rule == "expr expr PLUS term" && isPointer(core->children[0]) &&
        getConstant(core->children[2], value) && value >= -32 && value <= 31) {
        offset = value * 8;
        return core->children[0];
    }
    if (core->rule == "expr expr MINUS term" && isPointer(core->children[0]) &&
        getConstant(core->children[2], value) && value >= -31 && value <= 32) {
        offset = -value * 8;
        return core->children[0];
    }
    offset = 0;
    return address;
}

// &lvalue, the address goes in x0
void genAddressOf(Node* lvalue) {
    lvalue = skipLvalueBrackets(lvalue);
    if (lvalue->rule == "lvalue STAR factor") {
        // &(*p) is just p
        genExpr(lvalue->children[1]);
    } else {
        // a variable is at x29 + its offset
        loadNumber("x0", variableOffset[lvalue->children[0]->lexeme]);
        emit("    add x0, x29, x0");
    }
}

// factor -> ID LPAREN RPAREN / ID LPAREN arglist RPAREN
// push the arguments (first one first), call, then pop them back off
void genCall(Node* node) {
    vector<Node*> args = argList(node);
    for (int i = 0; i < (int)args.size(); i++) {
        genExpr(args[i]);
        push("x0");
    }

    // procedure labels start with F so they can't clash with our labels or
    // with print/init/new/delete
    loadConstant("x16", "F" + node->children[0]->lexeme);
    emit("    blr x16");

    for (int i = 0; i < (int)args.size(); i++) {
        emit("    add sp, sp, x8");
    }
}

// code for expr / term / factor, result goes in x0
void genExpr(Node* node) {
    long long value = 0;
    if (getConstant(node, value)) {
        loadNumber("x0", value);
        return;
    }

    string rule = node->rule;

    if (rule == "expr term" || rule == "term factor") {
        genExpr(node->children[0]);

    } else if (rule == "factor LPAREN expr RPAREN") {
        genExpr(node->children[1]);

    } else if (isBinaryOp(node)) {
        genBinary(node);

    } else if (rule == "factor ID") {
        loadVariable("x0", node->children[0]->lexeme);

    } else if (rule == "factor NULL") {
        loadConstant("x0", NULL_VALUE);

    } else if (rule == "factor STAR factor") {
        int offset = 0;
        genExpr(splitOffset(node->children[1], offset));
        emit("    ldur x0, [x0, " + to_string(offset) + "]");

    } else if (rule == "factor AMP lvalue") {
        genAddressOf(node->children[1]);

    } else if (rule == "factor NEW LONG LBRACK expr RBRACK") {
        // new takes the number of words in x0 and gives back the address in
        // x0 (it keeps all the other registers the same)
        genExpr(node->children[3]);
        loadConstant("x16", "new");
        emit("    blr x16");
        // new gives back 0 when it fails, but WLP4 wants NULL
        string okLabel = newLabel("newOk");
        emit("    cmp x0, xzr");
        emit("    b.ne " + okLabel);
        loadConstant("x0", NULL_VALUE);
        emit(okLabel + ":");

    } else if (rule == "factor GETCHAR LPAREN RPAREN") {
        // reading the I/O address gives the next byte (or -1 for EOF)
        loadConstant("x10", IO_ADDRESS);
        emit("    ldur x0, [x10, 0]");

    } else if (rule == "factor ID LPAREN RPAREN" || rule == "factor ID LPAREN arglist RPAREN") {
        genCall(node);
    }
}

// code for a test, compares the left side with the right side.
// returns the condition code that's true when the test is true so the
// caller can branch on it
string genTest(Node* node) {
    long long value = 0;
    if (getConstant(node->children[2], value) && value == 0) {
        // comparing with 0, xzr is already 0
        genExpr(node->children[0]);
        emit("    cmp x0, xzr");
    } else {
        string a;
        string b;
        genBothSides(node->children[0], node->children[2], a, b);
        emit("    cmp " + a + ", " + b);
    }

    // pointers are addresses so they get compared as unsigned numbers
    // (lo/ls/hs/hi instead of lt/le/ge/gt), otherwise big addresses look negative
    bool pointers = isPointer(node->children[0]);
    string op = node->children[1]->kind;
    if (op == "EQ") return "eq";
    if (op == "NE") return "ne";
    if (op == "LT") return pointers ? "lo" : "lt";
    if (op == "LE") return pointers ? "ls" : "le";
    if (op == "GE") return pointers ? "hs" : "ge";
    return pointers ? "hi" : "gt";
}

// the condition that's true when the given one is false
string opposite(const string& cond) {
    if (cond == "eq") return "ne";
    if (cond == "ne") return "eq";
    if (cond == "lt") return "ge";
    if (cond == "ge") return "lt";
    if (cond == "le") return "gt";
    if (cond == "gt") return "le";
    if (cond == "lo") return "hs";
    if (cond == "hs") return "lo";
    if (cond == "ls") return "hi";
    return "ls";   // hi
}

void genStatements(Node* node);   // if/while need this

// code for one statement
void genStatement(Node* node) {
    string rule = node->rule;

    if (rule == "statement lvalue BECOMES expr SEMI") {
        Node* lvalue = skipLvalueBrackets(node->children[0]);
        Node* expr = node->children[2];
        if (lvalue->rule == "lvalue ID") {
            genExpr(expr);
            storeVariable("x0", lvalue->children[0]->lexeme);
            return;
        }

        // *factor = expr
        int offset = 0;
        Node* address = splitOffset(lvalue->children[1], offset);
        string valueReg = "x1";
        if (isSimple(expr)) {
            // number/variable: work out the address, then load the value right into x1
            genExpr(address);
            loadSimple("x1", expr);
        } else if (sparesInUse < NUM_SPARES && !hasCall(address)) {
            // the right side goes first (like C++), and waits in a spare
            // register while we work out the address
            genExpr(expr);
            valueReg = SPARE_REGS[sparesInUse];
            sparesInUse++;   // so working out the address can't use this one too
            emit("    add " + valueReg + ", x0, xzr");
            genExpr(address);
            sparesInUse--;
        } else {
            // same but the address calls something, so push the value instead
            genExpr(expr);
            push("x0");
            genExpr(address);
            pop("x1");
        }
        emit("    stur " + valueReg + ", [x0, " + to_string(offset) + "]");

    } else if (rule == "statement IF LPAREN test RPAREN LBRACE statements RBRACE "
                       "ELSE LBRACE statements RBRACE") {
        string number = to_string(labelCounter);
        labelCounter++;
        string elseLabel = "else" + number;
        string endLabel = "endIf" + number;

        bool emptyElse = node->children[9]->rule == "statements .EMPTY";
        // where to go when the test is false. if the else is empty (happens a
        // lot), there's nothing to jump over so go straight to the end
        string falseLabel = elseLabel;
        if (emptyElse) {
            falseLabel = endLabel;
        }

        string condition = genTest(node->children[2]);
        // b.cond can only jump ~1MB. no tree node turns into anywhere close to
        // 50 bytes of code, so if the then part is under 10000 nodes it's
        // definitely close enough to b.cond straight past it. otherwise skip
        // over a normal b (like A7), which can go way farther
        if (countNodes(node->children[5]) < 10000) {
            emit("    b." + opposite(condition) + " " + falseLabel);
        } else {
            emit("    b." + condition + " 8");   // true -> skip the next line
            emit("    b " + falseLabel);         // false -> go to else / end
        }

        genStatements(node->children[5]);
        if (!emptyElse) {
            emit("    b " + endLabel);
            emit(elseLabel + ":");
            genStatements(node->children[9]);
        }
        emit(endLabel + ":");

    } else if (rule == "statement WHILE LPAREN test RPAREN LBRACE statements RBRACE") {
        // the test goes at the bottom of the loop, so going around the loop
        // only takes one branch (back up to the top) instead of two
        string number = to_string(labelCounter);
        labelCounter++;
        string loopLabel = "whileLoop" + number;
        string testLabel = "whileTest" + number;

        emit("    b " + testLabel);
        emit(loopLabel + ":");
        int loopStart = bytesEmitted;
        genStatements(node->children[5]);
        emit(testLabel + ":");
        string condition = genTest(node->children[2]);

        // b.cond can only jump ~1MB. we know how big the loop came out, so
        // only use it if the top is close enough (it always is unless the
        // loop is enormous), otherwise skip over a normal b like with if
        if (bytesEmitted - loopStart < 1000000) {
            emit("    b." + condition + " " + loopLabel);
        } else {
            emit("    b." + opposite(condition) + " 8");
            emit("    b " + loopLabel);
        }

    } else if (rule == "statement PUTCHAR LPAREN expr RPAREN SEMI") {
        genExpr(node->children[2]);
        // writing to I/O address + 8 prints the lowest byte
        loadConstant("x10", IO_ADDRESS);
        emit("    stur x0, [x10, 8]");

    } else if (rule == "statement PRINTLN LPAREN expr RPAREN SEMI") {
        genExpr(node->children[2]);
        // our own print procedure (at the end of the program) prints x0.
        // blr messes up x30 but every procedure already saved it at the start
        loadConstant("x16", "printNumber");
        emit("    blr x16");

    } else if (rule == "statement DELETE LBRACK RBRACK expr SEMI") {
        // deleting NULL does nothing (the library's delete would crash on it)
        string skipLabel = newLabel("skipDelete");
        genExpr(node->children[3]);
        loadConstant("x1", NULL_VALUE);
        emit("    cmp x0, x1");
        emit("    b.eq " + skipLabel);
        loadConstant("x16", "delete");
        emit("    blr x16");
        emit(skipLabel + ":");
    }
}

void genStatements(Node* node) {
    vector<Node*> list = statementList(node);
    for (int i = 0; i < (int)list.size(); i++) {
        genStatement(list[i]);
    }
}

// next free spot for a local variable, goes down by 8 each time
int nextOffset = 0;

// each declaration gets the next spot and its value gets pushed
void genDcls(Node* node) {
    vector<Node*> list = dclsList(node);
    for (int i = 0; i < (int)list.size(); i++) {
        string name = list[i]->children[1]->children[1]->lexeme;   // dcl -> type ID
        Node* valueToken = list[i]->children[3];                    // NUM or NULL

        variableOffset[name] = nextOffset;
        nextOffset -= 8;
        if (valueToken->kind == "NUM") {
            loadNumber("x0", parseNumber(valueToken->lexeme));
        } else {
            loadConstant("x0", NULL_VALUE);
        }
        push("x0");
    }
}

// does the program use new or delete anywhere? then wain has to call init
bool programUsesHeap = false;

// fills in addressTaken for a procedure: every variable that shows up as &x
// (or &(x)) somewhere in it
void findAddressTaken(Node* proc) {
    addressTaken.clear();
    vector<Node*> stack;
    stack.push_back(proc);
    while (!stack.empty()) {
        Node* node = stack.back();
        stack.pop_back();
        if (node->rule == "factor AMP lvalue") {
            Node* lvalue = skipLvalueBrackets(node->children[1]);
            if (lvalue->rule == "lvalue ID") {
                addressTaken[lvalue->children[0]->lexeme] = true;
            }
        }
        for (int i = 0; i < (int)node->children.size(); i++) {
            stack.push_back(node->children[i]);
        }
    }
}

// code for wain or another procedure
//
// procedure -> LONG ID LPAREN params RPAREN LBRACE dcls statements RETURN expr SEMI RBRACE
//               0    1   2      3      4      5      6     7         8     9    10   11
// main -> LONG WAIN LPAREN dcl COMMA dcl RPAREN LBRACE dcls statements RETURN expr SEMI RBRACE
//          0    1     2     3   4     5   6      7      8      9        10    11   12   13
//
// stack frame (x29 points at the saved x29):
//   x29 + 8 and up       the arguments (the caller pushed them, first one highest up)
//   x29                  saved x29
//   x29 - 8              saved x30
//   x29 - 16, - 24 ...   local variables, then anything pushed while working
void genProcedure(Node* proc) {
    bool isWain = proc->kind == "main";
    variableOffset.clear();
    findAddressTaken(proc);

    if (isWain) {
        emit("wain:");
        loadConstant("x8", "8");   // x8 stays 8 the whole time
    } else {
        emit("F" + proc->children[1]->lexeme + ":");
    }

    // blr changes x30, so x30 only needs saving if this procedure calls
    // something (another procedure, new, delete, println, or init in wain)
    bool calls = containsKind(proc, "NEW") || containsKind(proc, "DELETE") ||
                 containsKind(proc, "PRINTLN") || hasCall(proc) ||
                 (isWain && programUsesHeap);

    // save the old frame pointer (and return address) right under sp, then
    // point x29 at them and move sp under them (cheaper than 2 pushes)
    emit("    stur x29, [sp, -8]");
    if (calls) {
        emit("    stur x30, [sp, -16]");
    }
    emit("    sub x29, sp, x8");
    emit("    sub sp, x29, x8");

    Node* dcls;
    Node* statements;
    Node* returnExpr;
    if (isWain) {
        // wain's parameters come in x0 and x1, so push them like they're the
        // first two local variables
        string firstParam = proc->children[3]->children[1]->lexeme;   // dcl -> type ID
        string secondParam = proc->children[5]->children[1]->lexeme;
        variableOffset[firstParam] = -16;
        push("x0");
        variableOffset[secondParam] = -24;
        push("x1");
        nextOffset = -32;

        // init sets up the heap. it takes the size of the array in x1 (0 if
        // wain doesn't get an array) and keeps every register the same
        if (programUsesHeap) {
            if (proc->children[3]->children[0]->rule != "type LONG STAR") {
                emit("    sub x1, x1, x1");
            }
            loadConstant("x16", "init");
            emit("    blr x16");
        }

        dcls = proc->children[8];
        statements = proc->children[9];
        returnExpr = proc->children[11];
    } else {
        // argument i (from 0) out of n is at x29 + 8 + 8 * (n - 1 - i)
        vector<Node*> params = paramList(proc->children[3]);
        int n = params.size();
        for (int i = 0; i < n; i++) {
            variableOffset[params[i]->children[1]->lexeme] = 8 + 8 * (n - 1 - i);
        }
        nextOffset = -16;

        dcls = proc->children[6];
        statements = proc->children[7];
        returnExpr = proc->children[9];
    }

    genDcls(dcls);
    genStatements(statements);
    genExpr(returnExpr);   // return value ends up in x0

    // get x30 back, put sp back where it was when we got called (x29 + 8),
    // then get the old x29 back
    if (calls) {
        emit("    ldur x30, [x29, -8]");
    }
    emit("    add sp, x29, x8");
    emit("    ldur x29, [x29, 0]");
    emit("    br x30");
}

// our own println procedure. print.com does a recursive call for every digit,
// which takes a lot of instructions, so this uses a loop instead (same idea
// as A3): find the biggest power of 10 that's <= the number, then print
// number / power, take that off, divide the power by 10, and repeat.
// prints x0 and a newline. it changes x0-x7, which is fine since println is
// a whole statement so those don't hold anything we need
void genPrintNumber() {
    emit("printNumber:");
    loadConstant("x1", IO_ADDRESS);
    loadNumber("x2", 10);                  // 10 is also the newline character
    emit("    cmp x0, xzr");
    emit("    b.ge printNumberPositive");

    // negative: print a minus sign and flip the number around. the smallest
    // number stays the same when flipped, but udiv treats it as unsigned so
    // it still prints right
    loadNumber("x3", 45);                  // '-'
    emit("    stur x3, [x1, 8]");
    emit("    sub x3, x3, x3");
    emit("    sub x0, x3, x0");

    emit("printNumberPositive:");
    // x4 = biggest power of 10 that's <= x0 (keep going while x4 <= x0 / 10)
    emit("    udiv x3, x0, x2");
    loadNumber("x4", 1);
    emit("    b printNumberPowerTest");
    emit("printNumberPowerLoop:");
    emit("    mul x4, x4, x2");
    emit("printNumberPowerTest:");
    emit("    cmp x4, x3");
    emit("    b.ls printNumberPowerLoop");

    // print the digits, biggest first
    loadNumber("x6", 48);                  // '0'
    emit("printNumberDigit:");
    emit("    udiv x5, x0, x4");          // the digit
    emit("    add x7, x5, x6");
    emit("    stur x7, [x1, 8]");
    emit("    mul x5, x5, x4");           // take it off the number
    emit("    sub x0, x0, x5");
    emit("    udiv x4, x4, x2");          // next power down
    emit("    cmp x4, xzr");
    emit("    b.ne printNumberDigit");

    emit("    stur x2, [x1, 8]");         // newline
    emit("    br x30");
}

int main() {
    Node* root = readTree();

    // start -> BOF procedures EOF
    // procedures -> procedure procedures, until procedures -> main at the end
    vector<Node*> procedures;
    Node* node = root->children[1];
    while (node->rule == "procedures procedure procedures") {
        procedures.push_back(node->children[0]);
        node = node->children[1];
    }
    Node* mainNode = node->children[0];

    // only import what's used, so programs without new/delete still work with
    // binasm. (println uses our own print procedure, so no print.com)
    bool usesPrintln = containsKind(root, "PRINTLN");
    programUsesHeap = containsKind(root, "NEW") || containsKind(root, "DELETE");
    if (programUsesHeap) {
        emit(".import init");
        emit(".import new");
        emit(".import delete");
    }

    // wain goes first since the program starts running at the top
    genProcedure(mainNode);
    for (int i = 0; i < (int)procedures.size(); i++) {
        genProcedure(procedures[i]);
    }
    if (usesPrintln) {
        genPrintNumber();
    }

    deleteTree(root);
    return 0;
}
