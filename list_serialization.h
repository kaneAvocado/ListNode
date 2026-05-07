#ifndef LIST_SERIALIZATION_H_
#define LIST_SERIALIZATION_H_

#include <cstdint>
#include <iosfwd>
#include <string>

struct ListNode {
  ListNode* prev = nullptr;
  ListNode* next = nullptr;
  ListNode* rand = nullptr;
  std::string data;
};

ListNode* BuildListFromText(std::istream& input);
void Serialize(const ListNode* head, std::ostream& output);
ListNode* Deserialize(std::istream& input);
void DestroyList(ListNode* head);

#endif  // LIST_SERIALIZATION_H_
