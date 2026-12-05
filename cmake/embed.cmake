# Turns a file into a C++ source with a char array (cmake -P script):
#   cmake -DIN=web/index.html -DOUT=index_html.cpp -DNAME=kIndexHtml -P embed.cmake
file(READ ${IN} hex HEX)
string(LENGTH "${hex}" hexlen)
math(EXPR size "${hexlen} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "'\\\\x\\1'," bytes "${hex}")
file(WRITE ${OUT} "// Generated from ${IN} by cmake/embed.cmake. Do not edit.\n#include <cstddef>\nextern const char ${NAME}[] = {${bytes} 0};\nextern const std::size_t ${NAME}Size = ${size};\n")
