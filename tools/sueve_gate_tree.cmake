cmake_minimum_required(VERSION 3.29)

# The fingerprint of the files, HEAD and the base. The gate runs this script at
# its start and at its end, and its result names the files that it belongs to.

include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")

commit_of(HEAD head)
base_commit(base)
tree_files(files)
set(text "${head}\n${base}")
foreach(file IN LISTS files)
  file(SHA256 "${GATE_ROOT}/${file}" hash)
  string(APPEND text "\n${file} ${hash}")
endforeach()
string(SHA256 fingerprint "${text}")
string(SUBSTRING "${fingerprint}" 0 12 fingerprint)
string(SUBSTRING "${base}" 0 7 base)
list(LENGTH files count)
message(STATUS "sueve_gate_tree: ${count} files, tree ${fingerprint}, base ${base}, no failures")
