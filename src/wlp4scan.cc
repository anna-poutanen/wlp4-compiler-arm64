#include <iostream>
#include <string>
using namespace std;

bool isLetter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool isDigit(char c) {
  return c >= '0' && c <= '9';
}

// returns the token kind for a word: a keyword kind, or ID
string wordKind(string word) {
  if (word == "wain") return "WAIN";
  if (word == "long") return "LONG";
  if (word == "if") return "IF";
  if (word == "else") return "ELSE";
  if (word == "while") return "WHILE";
  if (word == "println") return "PRINTLN";
  if (word == "putchar") return "PUTCHAR";
  if (word == "getchar") return "GETCHAR";
  if (word == "return") return "RETURN";
  if (word == "NULL") return "NULL";
  if (word == "new") return "NEW";
  if (word == "delete") return "DELETE";
  return "ID";
}


// returns true if the number is bigger than the largest 64-bit value
bool isTooBig(string number) {
  string biggest = "9223372036854775807";
  if (number.size() > biggest.size()) return true;
  if (number.size() < biggest.size()) return false;
  return number > biggest;
}

int main() {
  // read the whole program into one string
  string program = "";
  string line;
  while (getline(cin, line)) {
    program += line + "\n";
  }

  string output = "";
  int i = 0;
  int n = program.size();

  while (i < n) {
    char c = program[i];
    char next = '\0';
    if (i + 1 < n) {
      next = program[i + 1];
    }

    if (c == ' ' || c == '\t' || c == '\n') {
      // whitespace: skip it
      i++;
    } else if (c == '/' && next == '/') {
      // comment: skip to the end of the line
      while (i < n && program[i] != '\n') {
        i++;
      }
    } else if (isLetter(c)) {
      // word: letters and digits, then check if it's a keyword
      string word = "";
      while (i < n && (isLetter(program[i]) || isDigit(program[i]))) {
        word += program[i];
        i++;
      }
      output += wordKind(word) + " " + word + "\n";
    } else if (isDigit(c)) {
      // number: a single 0, or digits that don't start with 0
      string number = "";
      if (c == '0') {
        number = "0";
        i++;
      } else {
        while (i < n && isDigit(program[i])) {
          number += program[i];
          i++;
        }
      }
      if (isTooBig(number)) {
        cerr << "ERROR: number too big" << endl;
        return 0;
      }
      output += "NUM " + number + "\n";
    } else if (c == '=' && next == '=') {
      output += "EQ ==\n";
      i += 2;
    } else if (c == '!' && next == '=') {
      output += "NE !=\n";
      i += 2;
    } else if (c == '<' && next == '=') {
      output += "LE <=\n";
      i += 2;
    } else if (c == '>' && next == '=') {
      output += "GE >=\n";
      i += 2;
    } else if (c == '=') {
      output += "BECOMES =\n";
      i++;
    } else if (c == '<') {
      output += "LT <\n";
      i++;
    } else if (c == '>') {
      output += "GT >\n";
      i++;
    } else if (c == '(') {
      output += "LPAREN (\n";
      i++;
    } else if (c == ')') {
      output += "RPAREN )\n";
      i++;
    } else if (c == '{') {
      output += "LBRACE {\n";
      i++;
    } else if (c == '}') {
      output += "RBRACE }\n";
      i++;
    } else if (c == '[') {
      output += "LBRACK [\n";
      i++;
    } else if (c == ']') {
      output += "RBRACK ]\n";
      i++;
    } else if (c == '+') {
      output += "PLUS +\n";
      i++;
    } else if (c == '-') {
      output += "MINUS -\n";
      i++;
    } else if (c == '*') {
      output += "STAR *\n";
      i++;
    } else if (c == '/') {
      output += "SLASH /\n";
      i++;
    } else if (c == '%') {
      output += "PCT %\n";
      i++;
    } else if (c == ',') {
      output += "COMMA ,\n";
      i++;
    } else if (c == ';') {
      output += "SEMI ;\n";
      i++;
    } else if (c == '&') {
      output += "AMP &\n";
      i++;
    } else {
      // not the start of any valid token
      cerr << "ERROR: invalid character" << endl;
      return 0;
    }
  }

  cout << output;
  return 0;
}