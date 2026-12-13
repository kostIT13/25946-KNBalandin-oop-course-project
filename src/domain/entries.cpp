#include "tournament.hpp"

#include <algorithm>
#include <utility>
#include <stdexcept>

namespace brackets {

std::string checkedName(std::string name, std::size_t limit) {
    const std::size_t first = name.find_first_not_of(" \t");
    if (first == std::string::npos) throw std::invalid_argument("Введите название или имя.");
    name = name.substr(first, name.find_last_not_of(" \t") - first + 1);
    std::size_t length = 0;
    for (std::size_t i = 0; i < name.size();) {
        const unsigned char lead = static_cast<unsigned char>(name[i++]);
        unsigned value = lead;
        int extra = 0;
        if (lead >= 0xC2 && lead <= 0xDF) { value &= 0x1F; extra = 1; }
        else if (lead >= 0xE0 && lead <= 0xEF) { value &= 0x0F; extra = 2; }
        else if (lead >= 0xF0 && lead <= 0xF4) { value &= 0x07; extra = 3; }
        else if (lead >= 0x80) throw std::invalid_argument("Имя должно быть в кодировке UTF-8.");
        const unsigned minimum[] = {0, 0x80, 0x800, 0x10000};
        for (int j = 0; j < extra; ++j) {
            if (i == name.size() || (static_cast<unsigned char>(name[i]) & 0xC0) != 0x80)
                throw std::invalid_argument("Имя должно быть в кодировке UTF-8.");
            value = (value << 6) | (static_cast<unsigned char>(name[i++]) & 0x3F);
        }
        if (value < minimum[extra] || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
            throw std::invalid_argument("Имя должно быть в кодировке UTF-8.");
        if (value < 32 || (value >= 127 && value <= 159))
            throw std::invalid_argument("Удалите управляющие символы из имени.");
        ++length;
    }
    if (length > limit) throw std::invalid_argument("Слишком длинное название или имя.");
    return name;
}

Tournament::Tournament(std::string name, EntryKind kind, Format format, int groups, int bestOf)
    : name_(checkedName(std::move(name), 60)), kind_(kind), format_(format),
      groupCount_(format == Format::groups ? groups : 0), bestOf_(bestOf) {
    if (format_ == Format::groups && groups != 2 && groups != 4 && groups != 8)
        throw std::invalid_argument("Выберите 2, 4 или 8 групп.");
    if ((bestOf != 1 && bestOf != 3 && bestOf != 5) || (format == Format::roundRobin && bestOf != 1))
        throw std::invalid_argument("Серии из 3 или 5 игр доступны только в матчах на выбывание.");
}

void Tournament::validateParticipant(Participant& participant, const Participant* previous) const {
    if (kind_ != EntryKind::legacy && participant.kind != kind_)
        throw std::invalid_argument("Этот участник не подходит для формата турнира.");
    participant.name = checkedName(std::move(participant.name), 40);
    if (std::any_of(participants_.begin(), participants_.end(),
                    [&](const Participant& player) { return &player != previous && player.name == participant.name; }))
        throw std::invalid_argument("Участник с таким именем уже есть.");
}

void Tournament::addParticipant(Participant participant) {
    if (started()) throw std::invalid_argument("Турнир уже начался.");
    if (participants_.size() == 32) throw std::invalid_argument("Максимум 32 участника.");
    validateParticipant(participant);
    participants_.push_back(std::move(participant));
}

void Tournament::removeParticipant(const std::string& name) {
    if (started()) throw std::invalid_argument("Турнир уже начался.");
    const std::vector<Participant>::iterator player = std::find_if(participants_.begin(), participants_.end(),
        [&](const Participant& participant) { return participant.name == name; });
    if (player == participants_.end()) throw std::invalid_argument("Участник не найден.");
    participants_.erase(player);
}

void Tournament::moveParticipant(const std::string& name, int direction) {
    if (started()) throw std::invalid_argument("Турнир уже начался.");
    if (direction != -1 && direction != 1) throw std::invalid_argument("Неверное направление перемещения.");
    const std::vector<Participant>::iterator player = std::find_if(participants_.begin(), participants_.end(),
        [&](const Participant& participant) { return participant.name == name; });
    if (player == participants_.end()) throw std::invalid_argument("Участник не найден.");
    const std::ptrdiff_t index = player - participants_.begin();
    const std::ptrdiff_t next = index + direction;
    if (next >= 0 && next < static_cast<std::ptrdiff_t>(participants_.size()))
        std::iter_swap(player, participants_.begin() + next);
}

void Tournament::withdrawParticipant(const std::string& name) {
    if (!started() || finished()) throw std::invalid_argument("Снятие доступно во время турнира.");
    const std::vector<Participant>::iterator player = std::find_if(participants_.begin(), participants_.end(),
        [&](const Participant& participant) { return participant.name == name; });
    if (player == participants_.end()) throw std::invalid_argument("Участник не найден.");
    player->withdrawn = true;
}

void Tournament::replaceParticipant(const std::string& name, Participant replacement) {
    if (started()) throw std::invalid_argument("Замена заявки доступна до старта.");
    const std::vector<Participant>::iterator player = std::find_if(participants_.begin(), participants_.end(),
        [&](const Participant& participant) { return participant.name == name; });
    if (player == participants_.end()) throw std::invalid_argument("Участник не найден.");
    validateParticipant(replacement, &*player);
    *player = std::move(replacement);
}

} 
