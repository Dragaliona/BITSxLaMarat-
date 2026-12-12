#pragma once
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>



class DataRepository {
    public:
        // Constructors here!
        ~DataRepository();
        DataRepository();
        
    private:
        // private members here!
        QSqlDatabase _db;

};
