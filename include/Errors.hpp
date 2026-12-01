#pragma once

#include <stdexcept>

namespace market {

class MarketError : public std::runtime_error 
{
public:
    using std::runtime_error::runtime_error;
};

// Erros que podem acontecer no simulador de Mercado
class ValidationError : public MarketError 
{
public:
    using MarketError::MarketError;
};

class NotFoundError : public MarketError 
{
public:
    using MarketError::MarketError;
};

class InsufficientResourcesError : public MarketError 
{
public:
    using MarketError::MarketError;
};

class BridgeError : public MarketError 
{
public:
    using MarketError::MarketError;
};

class StateFileError : public MarketError 
{
public:
    using MarketError::MarketError;
};

class InputClosedError : public MarketError 
{
public:
    using MarketError::MarketError;
};

}