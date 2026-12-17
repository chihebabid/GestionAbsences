#include "datastore.h"
#include <QtGlobal>

namespace dal {
    namespace {
        std::unique_ptr<IDataStore> s_store;
    }

    void setDataStore(std::unique_ptr<IDataStore> store) {
        s_store = std::move(store);
    }

    IDataStore &dataStore() {
        if (!s_store) {
            qFatal("Aucun SGBD configuré : appeler dal::setDataStore() dans main()");
        }
        return *s_store;
    }
}
