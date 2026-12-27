#pragma once
#include <string>
#include <vector>
#include <cstdint>
class EncryptionAdapter_189 { public: bool setupEncryption(const uint8_t*,std::size_t,bool){return false;} std::string sessionHash(){return {};} std::vector<uint8_t> r; const std::vector<uint8_t>& encryptionResponse(){return r;} };
