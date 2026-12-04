# Final project design log

**Author:** <Alex Zhang> · **P2 code used:** <instructor reference> · **P3 code used:** <instructor reference>
**Tools used:** I used Codex to plan the programming work into chunks, debugging sections in command policies and the LRU cache, implementing a proper naming scheme that self-documents, and fixing some test cases.

## 1. LRU cache: why get and put are O(1)

For a list with a head at A, connecting to B and followed by C at the tail, A is the most recently used and C is the next candidate for eviction. When B is requested, previous and next pointers hold information on its neighbors for the cache. A hash table tells the cache the location a key is stored at, and a doubly linked list tells the cache which links need to change. A table entry points at the node holding the value, allowing the node move while preserving the link from the table to the value.
Consider a hit on a middle node B between A and C, with H at the head. The cache will increment its hit count, set A's next pointer to C and C's previous pointer to A, connecting the neighboring keys. To put B first, B's previous pointer is set to null and B's next pointer is set to H, while H's previous pointer is set to B, and finally the head pointer is set to B. No update to the tail pointer is necessary for a hit on middle node.
When a new key arrives at a cache that is full, the implementation inserts the new node then evicts the old tail. The new node's links are initialized to null and its address is put in the table. It sets the new node’s previous pointer to null and its next pointer to the old head, points the old head’s previous pointer back to the new node, and makes the new node the new head. The old tail's table entry gets erased, its predecessor's next pointer is cleared and then it is deleted. Each operation interacts with a fixed number of links, and hash table operations take constant time, giving expected O(1) for both get and put.

## 2. Heap and top_k

To keep the largest values in the heap, the heap needs to remember the best candidates it has seen while running. Using a min-heap for this allows the most useful value to be readily available (the smallest value), as its value is the one that is easiest to beat by new entries. Once the heap fills up, values that can beat the root can replace it, and values that cannot will be discarded after comparison. Pushing or popping will travel in the worst case the height of a a heap of k entries, giving O(n log k) time for k at least two and O(k) extra space. On 100000 seeded random values with k equal to ten, the heap took 36.436 ms and the full sort took 158.863 ms. The test compared the ten returned values as well as their order.

## 3. BST height

When inserting IDs numbered 1 to 1000 into a BST, inserting them in ascending order produces a tree of height 1000. This is because each new insertion has a larger ID than the previous insertion, and is inserted as the right child of the last ID. Searching through this tree for the most recently inserted ID will mean traversing through every node in the tree. Inserting all the IDs after shuffling them with seed 050507 produces a BST of height 23, the variation in BST height based on insertion order can be addressed by using an AVL tree, and using rotations to keep height logarithmic.

## 4. Three colors in DFS

When a report needs both a table and a chart based on the same dataset, DFS visits that dataset once through the table and again through the chart. When the visit to the dataset finishes the first time, its marked as black. Once dataset is encountered again when chart needs it, it is marked black and can be skipped, both branches get their requirement. If dataset also requires report though, DFS will follow from report to table to datset and see an edge returning to the report marked gray, and discover a cycle. The color vector creates a distriguishing factor between nodes on the active path (gray) from nodes whose requirements have already been checked (black). A gray node signals a cycle, while a black node lets DFS reuse its earlier result.

## 5. Inverted index vs. linear scan

Each distinct word in the index stores a document ID once. When running a query the system will check the posting lists for the desired words and give a matching document one point for each posting list it appears in. The values below are gathered from the average from four queries for each dataset size, including a query with no matches. Indexes are already built before analyzing the time elapsed.
| Documents | Index (ms/query) | Linear (ms/query) |
|---|---|---|
| 100 | 0.418 | 3.029 |
| 1,000 | 0.282 | 14.572 |
| 5,000 | 0.981 | 81.151 |

Both methods produced identical IDs in identical order for every query. At 5,000 documents the linear scan took longer by a significant margin. The linear scan tokenizes every document again on every query, while the index reuses that work across queries and minimizes unnecesary work.

## 6. Threat model

The harness will check the program name against an allowlist and look for restricted patterns in the commandline, blocking programs in violation. Some programs like git and python 3 will require confirmation, a second check required by the threat model. Having a rate limiter restricts requests to up to five in a rolling minute window. These checks can miss a lot since a program name doesn't always reveal the functional af a particular script.

## 7. What I would design differently

Having a vector based graph makes one directino very easy, having a graph store its requirements means its very quick to identify and missing requirements for a given graph. What is not easy using this structure is seeing the requirements affected by the removal of some graph. If the frequency of reverse lookups increases, storing reverse links in something like a second adjacency list would cost some more memory and add overhead on insertions, but save a lot of repeated work in reverse lookups.
