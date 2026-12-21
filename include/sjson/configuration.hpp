#ifndef CONFIGURATION_H
#define CONFIGURATION_H

namespace sjson {

struct SerializeOptions {
    int indent = -1;
    char indent_char = ' ';
    bool ensure_ascii = false;
};

} // namespace sjson

#endif
