#ifndef DATASTORE_H
#define DATASTORE_H
#include "repositories.h"
#include <memory>

/*
 * Point d'accès unique au SGBD choisi pour l'application.
 * Le SGBD est sélectionné une seule fois dans main.cpp :
 *     dal::setDataStore(std::make_unique<SqliteDataStore>());
 */
namespace dal {
    void setDataStore(std::unique_ptr<IDataStore> store);
    IDataStore &dataStore();
}

#endif // DATASTORE_H
