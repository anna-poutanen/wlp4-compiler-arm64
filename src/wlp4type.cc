#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

struct Node {
    string line;
    string symbol;
    string type;
    vector<int> children;
};

vector<string> splitLine(const string &line) {
    vector<string> words;
    istringstream input(line);
    string word;

    while (input >> word) {
        words.push_back(word);
    }

    return words;
}

bool isNonterminal(const string &symbol) {
    static const set<string> nonterminals = {
        "start", "procedures", "procedure", "main", "params",
        "paramlist", "type", "dcl", "dcls", "statements",
        "statement", "test", "expr", "term", "factor",
        "arglist", "lvalue"
    };

    return nonterminals.count(symbol) != 0;
}

int readTree(vector<Node> &nodes) {
    string line;
    if (!getline(cin, line)) {
        return -1;
    }

    vector<string> words = splitLine(line);
    if (words.empty()) {
        return -1;
    }

    Node node;
    node.line = line;
    node.symbol = words[0];

    nodes.push_back(node);
    int nodeNumber = static_cast<int>(nodes.size()) - 1;

    // nonterminals have one child for every symbol on the right side
    if (isNonterminal(node.symbol)) {
        int childCount = static_cast<int>(words.size()) - 1;

        if (words.size() == 2 && words[1] == ".EMPTY") {
            childCount = 0;
        }

        for (int i = 0; i < childCount; i = i + 1) {
            int childNumber = readTree(nodes);
            nodes[nodeNumber].children.push_back(childNumber);
        }
    }

    return nodeNumber;
}

class SemanticAnalyzer {
private:
    vector<Node> &nodes;
    map<string, vector<string>> procedureSignatures;
    map<string, string> variables;
    bool errorFound;

    void recordError() {
        errorFound = true;
    }

    string getDeclaredType(int declarationNumber) {
        int typeNumber = nodes[declarationNumber].children[0];

        if (nodes[typeNumber].line == "type LONG") {
            return "long";
        }

        return "long*";
    }

    string getDeclaredName(int declarationNumber) {
        int identifierNumber = nodes[declarationNumber].children[1];
        vector<string> words = splitLine(nodes[identifierNumber].line);
        return words[1];
    }

    void declareVariable(int declarationNumber) {
        string name = getDeclaredName(declarationNumber);
        string type = getDeclaredType(declarationNumber);
        int identifierNumber = nodes[declarationNumber].children[1];

        if (variables.count(name) != 0) {
            recordError();
            return;
        }

        variables[name] = type;
        nodes[identifierNumber].type = type;
    }

    void collectParameterDeclarations(int nodeNumber, vector<int> &declarations) {
        Node &node = nodes[nodeNumber];

        if (node.line == "params .EMPTY") {
            return;
        }

        if (node.line == "params paramlist") {
            collectParameterDeclarations(node.children[0], declarations);
            return;
        }

        if (node.line == "paramlist dcl") {
            declarations.push_back(node.children[0]);
            return;
        }

        if (node.line == "paramlist dcl COMMA paramlist") {
            declarations.push_back(node.children[0]);
            collectParameterDeclarations(node.children[2], declarations);
        }
    }

    vector<string> getSignature(const vector<int> &declarations) {
        vector<string> signature;

        for (int i = 0; i < static_cast<int>(declarations.size()); i = i + 1) {
            signature.push_back(getDeclaredType(declarations[i]));
        }

        return signature;
    }

    void analyzeDeclarations(int nodeNumber) {
        Node &node = nodes[nodeNumber];

        if (node.line == "dcls .EMPTY") {
            return;
        }

        // the first child contains all declarations that came before this one
        analyzeDeclarations(node.children[0]);

        int declarationNumber = node.children[1];
        declareVariable(declarationNumber);

        string declaredType = getDeclaredType(declarationNumber);

        if (node.line == "dcls dcls dcl BECOMES NUM SEMI") {
            int numberToken = node.children[3];
            nodes[numberToken].type = "long";

            if (declaredType != "long") {
                recordError();
            }
        } else {
            int nullToken = node.children[3];
            nodes[nullToken].type = "long*";

            if (declaredType != "long*") {
                recordError();
            }
        }
    }

    string findVariableType(int identifierNumber) {
        vector<string> words = splitLine(nodes[identifierNumber].line);
        string name = words[1];

        if (variables.count(name) == 0) {
            recordError();
            return "";
        }

        string type = variables[name];
        nodes[identifierNumber].type = type;
        return type;
    }

    void collectArgumentTypes(int nodeNumber, vector<string> &argumentTypes) {
        Node &node = nodes[nodeNumber];

        if (node.line == "arglist expr") {
            argumentTypes.push_back(analyzeExpression(node.children[0]));
            return;
        }

        argumentTypes.push_back(analyzeExpression(node.children[0]));
        collectArgumentTypes(node.children[2], argumentTypes);
    }

    string analyzeProcedureCall(int nodeNumber) {
        Node &node = nodes[nodeNumber];
        int identifierNumber = node.children[0];
        vector<string> words = splitLine(nodes[identifierNumber].line);
        string procedureName = words[1];

        // a local variable with this name hides the procedure
        if (variables.count(procedureName) != 0) {
            recordError();
            node.type = "long";
            return "long";
        }

        if (procedureSignatures.count(procedureName) == 0) {
            recordError();
            node.type = "long";
            return "long";
        }

        vector<string> argumentTypes;
        if (node.line == "factor ID LPAREN arglist RPAREN") {
            collectArgumentTypes(node.children[2], argumentTypes);
        }

        vector<string> expectedTypes = procedureSignatures[procedureName];

        if (argumentTypes.size() != expectedTypes.size()) {
            recordError();
        } else {
            for (int i = 0; i < static_cast<int>(argumentTypes.size()); i = i + 1) {
                if (argumentTypes[i] != expectedTypes[i]) {
                    recordError();
                }
            }
        }

        node.type = "long";
        return "long";
    }

    string analyzeFactor(int nodeNumber) {
        Node &node = nodes[nodeNumber];
        string resultType;

        if (node.line == "factor ID") {
            resultType = findVariableType(node.children[0]);
        } else if (node.line == "factor NUM") {
            resultType = "long";
            nodes[node.children[0]].type = "long";
        } else if (node.line == "factor NULL") {
            resultType = "long*";
            nodes[node.children[0]].type = "long*";
        } else if (node.line == "factor LPAREN expr RPAREN") {
            resultType = analyzeExpression(node.children[1]);
        } else if (node.line == "factor AMP lvalue") {
            string lvalueType = analyzeExpression(node.children[1]);

            if (lvalueType != "long") {
                recordError();
            }

            resultType = "long*";
        } else if (node.line == "factor STAR factor") {
            string factorType = analyzeExpression(node.children[1]);

            if (factorType != "long*") {
                recordError();
            }

            resultType = "long";
        } else if (node.line == "factor NEW LONG LBRACK expr RBRACK") {
            string sizeType = analyzeExpression(node.children[3]);

            if (sizeType != "long") {
                recordError();
            }

            resultType = "long*";
        } else if (node.line == "factor GETCHAR LPAREN RPAREN") {
            resultType = "long";
        } else {
            resultType = analyzeProcedureCall(nodeNumber);
        }

        node.type = resultType;
        return resultType;
    }

    string analyzeLvalue(int nodeNumber) {
        Node &node = nodes[nodeNumber];
        string resultType;

        if (node.line == "lvalue ID") {
            resultType = findVariableType(node.children[0]);
        } else if (node.line == "lvalue STAR factor") {
            string factorType = analyzeExpression(node.children[1]);

            if (factorType != "long*") {
                recordError();
            }

            resultType = "long";
        } else {
            resultType = analyzeExpression(node.children[1]);
        }

        node.type = resultType;
        return resultType;
    }

    string analyzeTerm(int nodeNumber) {
        Node &node = nodes[nodeNumber];
        string resultType;

        if (node.line == "term factor") {
            resultType = analyzeExpression(node.children[0]);
        } else {
            string leftType = analyzeExpression(node.children[0]);
            string rightType = analyzeExpression(node.children[2]);

            if (leftType != "long" || rightType != "long") {
                recordError();
            }

            resultType = "long";
        }

        node.type = resultType;
        return resultType;
    }

    string analyzeExpr(int nodeNumber) {
        Node &node = nodes[nodeNumber];
        string resultType;

        if (node.line == "expr term") {
            resultType = analyzeExpression(node.children[0]);
        } else {
            string leftType = analyzeExpression(node.children[0]);
            string rightType = analyzeExpression(node.children[2]);

            if (node.line == "expr expr PLUS term") {
                if (leftType == "long" && rightType == "long") {
                    resultType = "long";
                } else if (leftType == "long*" && rightType == "long") {
                    resultType = "long*";
                } else if (leftType == "long" && rightType == "long*") {
                    resultType = "long*";
                } else {
                    recordError();
                }
            } else {
                if (leftType == "long" && rightType == "long") {
                    resultType = "long";
                } else if (leftType == "long*" && rightType == "long") {
                    resultType = "long*";
                } else if (leftType == "long*" && rightType == "long*") {
                    resultType = "long";
                } else {
                    recordError();
                }
            }
        }

        node.type = resultType;
        return resultType;
    }

    string analyzeExpression(int nodeNumber) {
        string symbol = nodes[nodeNumber].symbol;

        if (symbol == "factor") {
            return analyzeFactor(nodeNumber);
        }

        if (symbol == "lvalue") {
            return analyzeLvalue(nodeNumber);
        }

        if (symbol == "term") {
            return analyzeTerm(nodeNumber);
        }

        return analyzeExpr(nodeNumber);
    }

    void analyzeTest(int nodeNumber) {
        Node &node = nodes[nodeNumber];
        string leftType = analyzeExpression(node.children[0]);
        string rightType = analyzeExpression(node.children[2]);

        if (leftType != rightType) {
            recordError();
        }
    }

    void analyzeStatement(int nodeNumber) {
        Node &node = nodes[nodeNumber];

        if (node.line == "statement lvalue BECOMES expr SEMI") {
            string leftType = analyzeExpression(node.children[0]);
            string rightType = analyzeExpression(node.children[2]);

            if (leftType != rightType) {
                recordError();
            }
        } else if (node.line == "statement IF LPAREN test RPAREN LBRACE statements RBRACE ELSE LBRACE statements RBRACE") {
            analyzeTest(node.children[2]);
            analyzeStatements(node.children[5]);
            analyzeStatements(node.children[9]);
        } else if (node.line == "statement WHILE LPAREN test RPAREN LBRACE statements RBRACE") {
            analyzeTest(node.children[2]);
            analyzeStatements(node.children[5]);
        } else if (node.line == "statement PRINTLN LPAREN expr RPAREN SEMI") {
            string expressionType = analyzeExpression(node.children[2]);

            if (expressionType != "long") {
                recordError();
            }
        } else if (node.line == "statement PUTCHAR LPAREN expr RPAREN SEMI") {
            string expressionType = analyzeExpression(node.children[2]);

            if (expressionType != "long") {
                recordError();
            }
        } else if (node.line == "statement DELETE LBRACK RBRACK expr SEMI") {
            string expressionType = analyzeExpression(node.children[3]);

            if (expressionType != "long*") {
                recordError();
            }
        }
    }

    void analyzeStatements(int nodeNumber) {
        Node &node = nodes[nodeNumber];

        if (node.line == "statements .EMPTY") {
            return;
        }

        analyzeStatements(node.children[0]);
        analyzeStatement(node.children[1]);
    }

    void addProcedure(const string &name, const vector<string> &signature) {
        if (procedureSignatures.count(name) != 0) {
            recordError();
            return;
        }

        procedureSignatures[name] = signature;
    }

    void analyzeProcedure(int nodeNumber) {
        Node &node = nodes[nodeNumber];
        variables.clear();

        string procedureName;
        vector<int> parameterDeclarations;
        int declarationsNumber;
        int statementsNumber;
        int returnExpressionNumber;

        if (node.symbol == "main") {
            procedureName = "wain";
            parameterDeclarations.push_back(node.children[3]);
            parameterDeclarations.push_back(node.children[5]);
            declarationsNumber = node.children[8];
            statementsNumber = node.children[9];
            returnExpressionNumber = node.children[11];
        } else {
            int nameNumber = node.children[1];
            vector<string> words = splitLine(nodes[nameNumber].line);
            procedureName = words[1];
            collectParameterDeclarations(node.children[3], parameterDeclarations);
            declarationsNumber = node.children[6];
            statementsNumber = node.children[7];
            returnExpressionNumber = node.children[9];
        }

        vector<string> signature = getSignature(parameterDeclarations);

        // adding the signature now allows the procedure to call itself
        addProcedure(procedureName, signature);

        for (int i = 0; i < static_cast<int>(parameterDeclarations.size()); i = i + 1) {
            declareVariable(parameterDeclarations[i]);
        }

        if (node.symbol == "main" && signature[1] != "long") {
            recordError();
        }

        analyzeDeclarations(declarationsNumber);
        analyzeStatements(statementsNumber);

        string returnType = analyzeExpression(returnExpressionNumber);
        if (returnType != "long") {
            recordError();
        }
    }

    void analyzeProcedureList(int nodeNumber) {
        Node &node = nodes[nodeNumber];

        if (node.line == "procedures main") {
            analyzeProcedure(node.children[0]);
            return;
        }

        analyzeProcedure(node.children[0]);
        analyzeProcedureList(node.children[1]);
    }

public:
    SemanticAnalyzer(vector<Node> &treeNodes) : nodes(treeNodes) {
        errorFound = false;
    }

    bool analyze(int rootNumber) {
        if (rootNumber < 0) {
            return false;
        }

        Node &root = nodes[rootNumber];

        if (root.symbol == "start") {
            analyzeProcedureList(root.children[1]);
        } else {
            analyzeProcedureList(rootNumber);
        }

        return !errorFound;
    }
};

void printTree(const vector<Node> &nodes, int nodeNumber) {
    cout << nodes[nodeNumber].line;

    if (!nodes[nodeNumber].type.empty()) {
        cout << " : " << nodes[nodeNumber].type;
    }

    cout << '\n';

    for (int i = 0; i < static_cast<int>(nodes[nodeNumber].children.size()); i = i + 1) {
        printTree(nodes, nodes[nodeNumber].children[i]);
    }
}

int main() {
    vector<Node> nodes;
    int rootNumber = readTree(nodes);

    SemanticAnalyzer analyzer(nodes);

    if (!analyzer.analyze(rootNumber)) {
        cerr << "ERROR\n";
        return 0;
    }

    printTree(nodes, rootNumber);
    return 0;
}
