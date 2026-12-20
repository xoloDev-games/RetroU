// ROM-NORM-1: busqueda de la biblioteca sin mayusculas, tildes ni signos.
#include "search_fold.hpp"
#include <cassert>
#include <iostream>
#include <string>

static bool contains(const std::string &haystack, const std::string &needle)
{
    return haystack.find(needle) != std::string::npos;
}

int main()
{
    using retrou::searchFold;
    assert(searchFold("Pokémon Edición Roja") == "pokemon edicion roja");
    assert(searchFold("MARIO-KART: 64") == "mario kart 64");
    assert(searchFold("Mario.Kart_64") == "mario kart 64");
    assert(searchFold("  Doble   espacio  ") == "doble espacio");
    assert(searchFold("Año Señor") == "ano senor");
    assert(searchFold("Übermañana") == "ubermanana");
    assert(searchFold("Straße") == "strasse");
    assert(searchFold("Æon Øresund ĆčĐ") == "aeon oresund ccd");
    assert(searchFold("Zelda") == "zelda");
    assert(searchFold("") == "");
    // La consulta del teclado en pantalla (mayusculas) encuentra el titulo.
    const std::string pokemon = searchFold("Pokémon Edición Roja (Spain)");
    assert(contains(pokemon, searchFold("POKEMON")));
    assert(contains(pokemon, searchFold("edicion roja")));
    assert(contains(searchFold("Mario-Kart: Super Circuit"), searchFold("mario kart")));
    assert(!contains(pokemon, searchFold("zelda")));
    // Un byte UTF-8 incompleto no debe desbordar ni romper el resultado.
    std::string broken = "Pok";
    broken += static_cast<char>(0xC3);
    assert(searchFold(broken) == "pok");
    std::cout << "OK: busqueda sin mayusculas, tildes ni signos en todas las apps\n";
    return 0;
}
