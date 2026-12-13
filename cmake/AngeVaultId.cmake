# empreinte du moteur compilé, écrite à côté de lui : un module garde celle du moteur contre lequel il a été lié
file(SHA256 "${LIB}" id)
file(WRITE "${OUT}" "${id}")
