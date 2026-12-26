# Writes INPUT (text) into OUTPUT as a C++ array of string pieces (each well
# under the MSVC limit for one literal), joined at run time:
#   namespace sbr::embedded { extern const char* const NAME[]; extern const unsigned NAME_parts; }
file(READ "${INPUT}" content)
string(LENGTH "${content}" length)
set(piece 8000)
file(WRITE "${OUTPUT}" "// Generated from ${INPUT}; do not edit.\nnamespace sbr::embedded {\nextern const char* const ${NAME}[];\nextern const unsigned ${NAME}_parts;\nconst char* const ${NAME}[] = {\n")
set(at 0)
set(count 0)
# docs/394: a piece ends after a line break (ASCII), never inside a UTF-8 character. A piece cut inside one (the region
# data's 「条」) made MSVC run two pieces together: the array had one piece fewer than its count, and reading it crashed.
while(at LESS length)
  string(SUBSTRING "${content}" ${at} ${piece} part)
  string(LENGTH "${part}" partLength)
  math(EXPR end "${at} + ${partLength}")
  if(end LESS length)
    string(FIND "${part}" "\n" lastBreak REVERSE)
    if(lastBreak GREATER 0)
      math(EXPR keep "${lastBreak} + 1")
      string(SUBSTRING "${part}" 0 ${keep} part)
      set(partLength ${keep})
    endif()
  endif()
  file(APPEND "${OUTPUT}" "R\"SBR(${part})SBR\",\n")
  math(EXPR at "${at} + ${partLength}")
  math(EXPR count "${count} + 1")
endwhile()
file(APPEND "${OUTPUT}" "};\nconst unsigned ${NAME}_parts = ${count};\n}  // namespace sbr::embedded\n")
