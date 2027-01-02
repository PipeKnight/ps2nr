# AMD's shader text (ffx_fsr1.h, unchanged) as C++ for tests/fsr1_amd.cpp: "inout AF3 c" becomes "AF3 &c". The parts behind EASU and RCAS (film grain, tone
# mapping, dither) are left out.
file(READ "${SRC}" text)
string(FIND "${text}" "#if defined(A_GPU)\n // Maximum grain is" end)
if(end LESS 0)
    message(FATAL_ERROR "${SRC}: not the expected version")
endif()
string(SUBSTRING "${text}" 0 ${end} text)
string(REGEX REPLACE "(inout|out) (A[FHUP][1-4]) " "\\2 &" text "${text}")
file(WRITE "${OUT}" "${text}")
