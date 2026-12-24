/*
################################################################################
#
#  egs_brachy metadata.cpp
#  Copyright (C) 2026 Rowan Thomson, Dave Rogers, Randle Taylor, and Marc
#  Chamberland
#
#  This file is part of egs_brachy
#
#  egs_brachy is free software: you can redistribute it and/or modify it
#  under the terms of the GNU Affero General Public License as published
#  by the Free Software Foundation, either version 3 of the License, or
#  (at your option) any later version.
#
#  egs_brachy is distributed in the hope that it will be useful, but
#  WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
#  Affero General Public License for more details:
#  <http://www.gnu.org/licenses/>.
#
################################################################################
#
#  When egs_brachy is used for publications, please cite our paper:
#  M. J. P. Chamberland, R. E. P. Taylor, D. W. O. Rogers, and R. M. Thomson,
#  egs brachy: a versatile and fast Monte Carlo code for brachytherapy,
#  Phys. Med. Biol. 61, 8214-8231 (2016).
#
################################################################################
#
#  Author:        Marc Chamberland, 2026
#
################################################################################
*/

/*! \file metadata.cpp
 *  \brief Metadata of the output files, written as JSON
 * */

#include "metadata.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>

#include "egs_application.h"
#include "egs_input.h"

static string quote(const string &text) {
    string result = "\"";
    for (size_t i=0; i < text.size(); i++) {
        unsigned char c = text[i];
        if (c == '"' || c == '\\') {
            result += '\\';
            result += c;
        } else if (c < 0x20) {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\u%04x", c);
            result += buf;
        } else {
            result += c;
        }
    }
    return result + "\"";
}

static string number(double value, int digits=12) {
    if (!std::isfinite(value)) {
        return "null";
    }
    ostringstream out;
    out << std::setprecision(digits) << value;
    return out.str();
}

/* indent all lines but the first */
static string indent(const string &text) {
    string result;
    for (size_t i=0; i < text.size(); i++) {
        result += text[i];
        if (text[i] == '\n') {
            result += "    ";
        }
    }
    return result;
}

void EB_JSONObject::addRaw(const string &name, const string &text) {
    members += n_members++ ? ",\n" : "";
    members += quote(name) + ": " + text;
}

void EB_JSONObject::add(const string &name, const string &value) {
    addRaw(name, quote(value));
}

void EB_JSONObject::add(const string &name, double value, int digits) {
    addRaw(name, number(value, digits));
}

void EB_JSONObject::add(const string &name, EGS_I64 value) {
    ostringstream out;
    out << value;
    addRaw(name, out.str());
}

void EB_JSONObject::addValue(const string &name, const string &text) {
    if (!text.empty() && text.find_first_not_of("0123456789") == string::npos && (text[0] != '0' || text.size() == 1)) {
        addRaw(name, text);
        return;
    }
    char *end = NULL;
    double value = strtod(text.c_str(), &end);
    bool is_number = !text.empty() && text.find_first_not_of("0123456789+-.eE") == string::npos && *end == '\0';
    if (is_number) {
        add(name, value);
    } else {
        add(name, text);
    }
}

void EB_JSONObject::add(const string &name, const vector<EGS_Float> &values) {
    string text = "[";
    for (size_t i=0; i < values.size(); i++) {
        text += (i ? ", " : "") + number(values[i]);
    }
    addRaw(name, text + "]");
}

void EB_JSONObject::add(const string &name, const EB_JSONObject &object) {
    addRaw(name, object.str());
}

void EB_JSONObject::add(const string &name, const vector<EB_JSONObject> &objects) {
    string text = "[";
    for (size_t i=0; i < objects.size(); i++) {
        text += (i ? ", " : "") + objects[i].str();
    }
    addRaw(name, text + "]");
}

void EB_JSONObject::merge(const EB_JSONObject &object) {
    if (object.n_members > 0) {
        members += (n_members ? ",\n" : "") + object.members;
        n_members += object.n_members;
    }
}

string EB_JSONObject::str() const {
    if (n_members == 0) {
        return "{}";
    }
    return "{\n    " + indent(members) + "\n}";
}

static bool endsWith(const string &text, const string &end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

/* The metadata of a dose file have the extension .json instead of .3ddose.
 * Other files keep theirs, since a phantom can have several of them. */
static string metadataExtension(string extension) {
    const string removed[] = {".gz", ".3ddose"};
    for (int i=0; i < 2; i++) {
        if (endsWith(extension, removed[i])) {
            extension.erase(extension.size() - removed[i].size());
        }
    }
    return extension + ".json";
}

static string metadataFormat(const string &kind) {
    return "egs_brachy " + kind + " metadata";
}

string readMetadata(const string &json_file, const string &kind) {
    ifstream in(json_file.c_str());
    ostringstream content;
    if (!in || !(content << in.rdbuf())) {
        return "";
    }
    // the last brace is the only one at the start of a line
    const string text = content.str(), end = "\n}\n";
    const string start = "{\n    \"format\": " + quote(metadataFormat(kind)) + ",\n";
    if (text.compare(0, start.size(), start) != 0 || !endsWith(text, end)) {
        return "";
    }
    return text.substr(0, text.size() - 1);
}

string metadataMember(const string &metadata, const string &name) {
    // The object is the first one, and its members are indented by two levels.
    // A line break inside of a value is escaped (see quote).
    const string line = "\n        ";
    const string start = line + quote(name) + ": ";
    size_t first = metadata.find(start);
    if (first == string::npos) {
        return "";
    }
    first += start.size();
    if (metadata[first] != '{') {
        const string value = metadata.substr(first, metadata.find('\n', first) - first);
        return endsWith(value, ",") ? value.substr(0, value.size() - 1) : value;
    }
    // an object, without its indentation
    string value = metadata.substr(first, metadata.find(line + "}", first) + line.size() + 1 - first);
    for (size_t i = value.find(line); i != string::npos; i = value.find(line, i + 1)) {
        value.erase(i + 1, line.size() - 1);
    }
    return value;
}

void EB_MetadataWriter::write(const string &extension, const string &kind, const EB_JSONObject &description,
                              const EB_JSONObject &phantom) const {

    // An earlier file is in the output directory. The files of this run are in
    // its temporary directory, and are moved there at the end.
    const string json_file = app->constructIOFileName(metadataExtension(extension).c_str(), enabled);
    writeTo(json_file, kind, app->getOutputFile() + extension, description, phantom);
}

void EB_MetadataWriter::writeTo(const string &json_file, const string &kind, const string &file,
                                const EB_JSONObject &description, const EB_JSONObject &phantom) const {

    if (!enabled) {
        // not those of another file, e.g. X.3ddose when X.3ddose.gz is written
        if (metadataMember(readMetadata(json_file, kind), "file") == quote(file)) {
            remove(json_file.c_str());
        }
        return;
    }

    EB_JSONObject about;
    about.add("file", file);
    about.merge(description);

    EB_JSONObject json;
    json.add("format", metadataFormat(kind));
    json.add("format version", 1);
    json.add(kind, about);
    if (!phantom.empty()) {
        json.add("phantom", phantom);
    }
    json.merge(simulation);

    ofstream out(json_file.c_str());
    out << json.str() << "\n";
    out.close();
    if (!out) {
        egsWarning("\nCould not write the metadata file %s\n", json_file.c_str());
    }
}

/* The Makefile defines these macros for this file only. They can be missing or
 * empty, e.g. without git. */
static void addCommit(EB_JSONObject &code, const string &name, const string &value) {
    if (!value.empty()) {
        code.add(name, value);
    }
}

static void addCode(EB_JSONObject &code, const EB_Origin &origin) {
    addCommit(code, "release", origin.release);
    addCommit(code, "egs_brachy commit", origin.egs_brachy_commit);
    addCommit(code, "EGSnrc_CLRP commit", origin.egsnrc_commit);
}

EB_JSONObject codeMetadata() {
    EB_JSONObject code;
    code.add("application", "egs_brachy");
    EB_Origin origin;
    origin.setCode();
    addCode(code, origin);
    return code;
}

void EB_Origin::setCode() {
#ifdef EGS_RELEASE
    release = EGS_RELEASE;
#endif
#ifdef EGS_BRACHY_HASH
    egs_brachy_commit = EGS_BRACHY_HASH;
#endif
#ifdef EGS_CLRP_HASH
    egsnrc_commit = EGS_CLRP_HASH;
#endif
}

EB_JSONObject EB_Origin::metadata() const {
    EB_JSONObject origin;
    if (known()) {
        origin.add("input file SHA-256", input_sha256);
        origin.add("resolved input SHA-256", resolved_input_sha256);
        addCode(origin, *this);
    }
    return origin;
}

void EB_Origin::write(std::ostream &out) const {
    out << input_sha256 << "\t" << resolved_input_sha256 << "\t" << release << "\t"
        << egs_brachy_commit << "\t" << egsnrc_commit << "\n";
}

bool EB_Origin::read(std::istream &in) {
    string line;
    if (!getline(in, line)) {
        return false;
    }
    string *fields[] = {&input_sha256, &resolved_input_sha256, &release, &egs_brachy_commit, &egsnrc_commit};
    istringstream values(line);
    for (int i=0; i < 5; i++) {
        fields[i]->clear();
        getline(values, *fields[i], '\t');
    }
    return true;
}

static string trim(const string &s) {
    size_t first = s.find_first_not_of(" \t\r\n");
    return first == string::npos ? "" : s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}

/* Text written with egsInformation while it is recorded. old_information is
 * the function to pass it on to, or NULL to only record it. */
static string recorded;
static EGS_InfoFunction old_information = NULL;

static void record(const char *format, ...) {
    va_list args, args2;
    va_start(args, format);
    va_copy(args2, args);
    int size = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (size > 0) {
        vector<char> buf(size+1);
        vsnprintf(&buf[0], buf.size(), format, args2);
        recorded += &buf[0];
        if (old_information) {
            old_information("%s", &buf[0]);
        }
    }
    va_end(args2);
}

void startRecordingInformation() {
    recorded.clear();
    old_information = egsSetInfoFunction(Information, record);
}

string stopRecordingInformation() {
    egsSetInfoFunction(Information, old_information);
    old_information = NULL;
    return recorded;
}

EB_JSONObject rngMetadata(const EGS_RandomGenerator *rndm) {

    // A generator only gives its seeds by printing them, as "name = value" lines
    recorded.clear();
    EGS_InfoFunction old_function = egsSetInfoFunction(Information, record);
    rndm->describeRNG();
    egsSetInfoFunction(Information, old_function);

    EB_JSONObject rng;
    istringstream lines(recorded);
    string line;
    while (getline(lines, line)) {
        size_t eq = line.find('=');
        string name = eq == string::npos ? "" : trim(line.substr(0, eq));
        if (!name.empty()) {
            rng.addValue(name, trim(line.substr(eq+1)));
        }
    }
    return rng;
}

EB_JSONObject transportMetadata(const string &log) {

    // The name is in the first 50 columns, the value in the others
    const size_t value_column = 50;

    EB_JSONObject transport;
    size_t start = log.find("Transport parameter and cross section options:");
    if (start == string::npos) {
        return transport;
    }
    istringstream lines(log.substr(start));
    string line;
    getline(lines, line); // title
    getline(lines, line); // line of =
    while (getline(lines, line) && line.compare(0, 3, "===") != 0) {
        if (line.size() > value_column) {
            transport.addValue(trim(line.substr(0, value_column)), trim(line.substr(value_column)));
        }
    }
    return transport;
}

static inline unsigned int rotateRight(unsigned int x, int n) {
    return (x >> n) | (x << (32-n));
}

string sha256(const string &text) {

    // FIPS 180-4. unsigned int has 32 bits on all the platforms of EGSnrc.
    static const unsigned int k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };
    unsigned int h[8] = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };

    // pad to a multiple of 64 bytes: a 1 bit, zeros and the length in bits
    string data = text;
    data += (char)0x80;
    data.append((119 - text.size() % 64) % 64, '\0');
    unsigned long long n_bits = 8ULL*text.size();
    for (int shift=56; shift >= 0; shift -= 8) {
        data += (char)((n_bits >> shift) & 0xff);
    }

    for (size_t block=0; block < data.size(); block += 64) {
        unsigned int w[64];
        for (int i=0; i < 16; i++) {
            w[i] = 0;
            for (int b=0; b < 4; b++) {
                w[i] = (w[i] << 8) | (unsigned char)data[block + 4*i + b];
            }
        }
        for (int i=16; i < 64; i++) {
            unsigned int s0 = rotateRight(w[i-15], 7) ^ rotateRight(w[i-15], 18) ^ (w[i-15] >> 3);
            unsigned int s1 = rotateRight(w[i-2], 17) ^ rotateRight(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        unsigned int v[8];
        for (int i=0; i < 8; i++) {
            v[i] = h[i];
        }
        for (int i=0; i < 64; i++) {
            unsigned int s1 = rotateRight(v[4], 6) ^ rotateRight(v[4], 11) ^ rotateRight(v[4], 25);
            unsigned int choice = (v[4] & v[5]) ^ (~v[4] & v[6]);
            unsigned int t1 = v[7] + s1 + choice + k[i] + w[i];
            unsigned int s0 = rotateRight(v[0], 2) ^ rotateRight(v[0], 13) ^ rotateRight(v[0], 22);
            unsigned int majority = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
            for (int n=7; n > 0; n--) {
                v[n] = v[n-1];
            }
            v[4] += t1;
            v[0] = t1 + s0 + majority;
        }
        for (int i=0; i < 8; i++) {
            h[i] += v[i];
        }
    }

    string result;
    for (int i=0; i < 8; i++) {
        char buf[9];
        snprintf(buf, sizeof(buf), "%08x", h[i]);
        result += buf;
    }
    return result;
}

string sha256File(const string &file_name) {
    ifstream in(file_name.c_str(), std::ios::binary);
    if (!in) {
        return "";
    }
    ostringstream content;
    content << in.rdbuf();
    return sha256(content.str());
}

string inputFilePath(int argc, char **argv, const string &app_dir) {
    string name;
    if (!EGS_Application::getArgument(argc, argv, "-i", "--input", name) || name.empty()) {
        return "";
    }
    const string extension = ".egsinp";
    size_t ext = name.rfind(extension);
    if (ext != string::npos) {
        name = name.substr(0, ext);
    }
    if (name.find(extension) == string::npos) {
        name += extension;
    }
    ifstream in(name.c_str());
    bool has_path = name.find_first_of("/\\") != string::npos;
    return in || has_path ? name : egsJoinPath(app_dir, name);
}

string resolvedInputSHA256(const string &file_name) {
    EGS_Input input;
    if (input.setContentFromFile(file_name.c_str())) {
        return "";
    }
    delete input.takeInputItem("run control");
    ostringstream text;
    input.print(0, text);
    return sha256(text.str());
}

string currentTimeUTC() {
    time_t now = time(NULL);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", gmtime(&now));
    return buf;
}
