#include "list_serialization.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <istream>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr uint32_t kMagic = 0x4c53544eU;
constexpr uint32_t kVersion = 1U;

void WriteRaw(std::ostream& output, const void* data, std::size_t size) {
  output.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
  if (!output) {
    throw std::runtime_error("Failed to write binary stream");
  }
}

void ReadRaw(std::istream& input, void* data, std::size_t size) {
  input.read(static_cast<char*>(data), static_cast<std::streamsize>(size));
  if (!input) {
    throw std::runtime_error("Failed to read binary stream");
  }
}

int64_t ParseRandIndex(const std::string& value) {
  std::size_t parsed = 0;
  long long parsed_value = 0;
  try {
    parsed_value = std::stoll(value, &parsed, 10);
  } catch (const std::exception&) {
    throw std::runtime_error("Invalid rand index");
  }
  if (parsed != value.size()) {
    throw std::runtime_error("Invalid rand index");
  }
  return static_cast<int64_t>(parsed_value);
}

void ValidateNodeCount(std::size_t count) {
  if (count > static_cast<std::size_t>(std::numeric_limits<int64_t>::max())) {
    throw std::runtime_error("Too many nodes");
  }
}

}  // namespace

ListNode* BuildListFromText(std::istream& input) {
  std::vector<ListNode*> nodes;
  std::vector<int64_t> rand_indices;
  std::string line;
  while (std::getline(input, line)) {
    const std::size_t delim_pos = line.rfind(';');
    if (delim_pos == std::string::npos) {
      DestroyList(nodes.empty() ? nullptr : nodes.front());
      throw std::runtime_error("Invalid input line format");
    }
    const std::string data = line.substr(0, delim_pos);
    const std::string rand_text = line.substr(delim_pos + 1);
    const int64_t rand_index = ParseRandIndex(rand_text);

    ListNode* node = new ListNode();
    node->data = data;
    if (!nodes.empty()) {
      node->prev = nodes.back();
      nodes.back()->next = node;
    }
    nodes.push_back(node);
    rand_indices.push_back(rand_index);
  }
  if (!input.eof()) {
    DestroyList(nodes.empty() ? nullptr : nodes.front());
    throw std::runtime_error("Failed to read text input");
  }
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const int64_t rand_index = rand_indices[i];
    if (rand_index == -1) {
      nodes[i]->rand = nullptr;
      continue;
    }
    if (rand_index < 0 ||
        rand_index >= static_cast<int64_t>(nodes.size())) {
      DestroyList(nodes.front());
      throw std::runtime_error("rand index out of range");
    }
    nodes[i]->rand = nodes[static_cast<std::size_t>(rand_index)];
  }
  return nodes.empty() ? nullptr : nodes.front();
}

void Serialize(const ListNode* head, std::ostream& output) {
  std::vector<const ListNode*> nodes;
  nodes.reserve(1024);
  const ListNode* current = head;
  while (current != nullptr) {
    nodes.push_back(current);
    current = current->next;
  }
  ValidateNodeCount(nodes.size());

  std::unordered_map<const ListNode*, int64_t> index_by_pointer;
  index_by_pointer.reserve(nodes.size() * 2 + 1);
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    index_by_pointer.emplace(nodes[i], static_cast<int64_t>(i));
  }

  const uint64_t node_count = static_cast<uint64_t>(nodes.size());
  WriteRaw(output, &kMagic, sizeof(kMagic));
  WriteRaw(output, &kVersion, sizeof(kVersion));
  WriteRaw(output, &node_count, sizeof(node_count));

  for (const ListNode* node : nodes) {
    if (node->data.size() > static_cast<std::size_t>(
            std::numeric_limits<uint32_t>::max())) {
      throw std::runtime_error("Node data is too large");
    }
    const uint32_t data_size = static_cast<uint32_t>(node->data.size());
    WriteRaw(output, &data_size, sizeof(data_size));
    if (data_size > 0) {
      WriteRaw(output, node->data.data(), data_size);
    }

    int64_t rand_index = -1;
    if (node->rand != nullptr) {
      const auto it = index_by_pointer.find(node->rand);
      if (it == index_by_pointer.end()) {
        throw std::runtime_error("rand points outside of list");
      }
      rand_index = it->second;
    }
    WriteRaw(output, &rand_index, sizeof(rand_index));
  }
}

ListNode* Deserialize(std::istream& input) {
  uint32_t magic = 0;
  uint32_t version = 0;
  uint64_t node_count_u64 = 0;
  ReadRaw(input, &magic, sizeof(magic));
  ReadRaw(input, &version, sizeof(version));
  ReadRaw(input, &node_count_u64, sizeof(node_count_u64));

  if (magic != kMagic) {
    throw std::runtime_error("Invalid binary magic");
  }
  if (version != kVersion) {
    throw std::runtime_error("Unsupported binary version");
  }
  if (node_count_u64 >
      static_cast<uint64_t>(std::numeric_limits<std::size_t>::max())) {
    throw std::runtime_error("Node count is too large");
  }

  const std::size_t node_count = static_cast<std::size_t>(node_count_u64);
  ValidateNodeCount(node_count);

  std::vector<ListNode*> nodes;
  std::vector<int64_t> rand_indices;
  nodes.reserve(node_count);
  rand_indices.reserve(node_count);

  try {
    for (std::size_t i = 0; i < node_count; ++i) {
      uint32_t data_size = 0;
      ReadRaw(input, &data_size, sizeof(data_size));
      std::string data;
      data.resize(data_size);
      if (data_size > 0) {
        ReadRaw(input, &data[0], data_size);
      }

      int64_t rand_index = -1;
      ReadRaw(input, &rand_index, sizeof(rand_index));

      ListNode* node = new ListNode();
      node->data = std::move(data);
      if (!nodes.empty()) {
        node->prev = nodes.back();
        nodes.back()->next = node;
      }
      nodes.push_back(node);
      rand_indices.push_back(rand_index);
    }
  } catch (const std::exception&) {
    DestroyList(nodes.empty() ? nullptr : nodes.front());
    throw;
  }

  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const int64_t rand_index = rand_indices[i];
    if (rand_index == -1) {
      nodes[i]->rand = nullptr;
      continue;
    }
    if (rand_index < 0 || rand_index >= static_cast<int64_t>(nodes.size())) {
      DestroyList(nodes.front());
      throw std::runtime_error("rand index out of range");
    }
    nodes[i]->rand = nodes[static_cast<std::size_t>(rand_index)];
  }

  return nodes.empty() ? nullptr : nodes.front();
}

void DestroyList(ListNode* head) {
  ListNode* current = head;
  while (current != nullptr) {
    ListNode* next = current->next;
    delete current;
    current = next;
  }
}
