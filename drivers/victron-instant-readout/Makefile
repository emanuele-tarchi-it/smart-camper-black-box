# Solo per lo strumento a riga di comando. I test usano PlatformIO.
CXX ?= c++
decode_advert: tools/decode_advert.cpp $(wildcard lib/*/*.cpp lib/*/*.h)
	$(CXX) -std=c++11 -Wall -Wextra -Werror -O1 -Ilib/vanlibre_model -Ilib/victron_ble $< $(wildcard lib/*/*.cpp) -o $@
