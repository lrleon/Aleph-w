# Changelog

All notable changes to Aleph-w are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [7.12.1](https://github.com/lrleon/Aleph-w/compare/v7.12.0...v7.12.1) (2026-12-30)


### Bug Fixes

* **flow:** Assign more pairs than the type of the costs counts ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Balance the totals of the supplies but for their rounding, and exactly with integers ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Circulate in a network with costs ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Join the sources and the sinks that come later to the super nodes that are there ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Keep open a terminal whose capacities do not fit in their type ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Leave a network as it was if the type of its flow throws in insert_arc() ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Leave open the mirror of an arc of infinite capacity with flow in Res_Filt ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Print the flows of 8 bits as numbers ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Refuse in decompose_flow() a flow whose cycles do not conserve it ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **flow:** Say the state, the bounds and the counts of the network simplex right ([#312](https://github.com/lrleon/Aleph-w/issues/312)) ([7f63847](https://github.com/lrleon/Aleph-w/commit/7f638473aeb9fe90c50f59097a303fc4940833d7))
* **graphs:** Copy the blocks of a graph whole, whatever marks other algorithms left ([#314](https://github.com/lrleon/Aleph-w/issues/314)) ([1f8ec6e](https://github.com/lrleon/Aleph-w/commit/1f8ec6ef3275df72a6cb8792611c8cc54b86bcf2))
* **graphs:** Follow vertical in generate_dot_file() ([#313](https://github.com/lrleon/Aleph-w/issues/313)) ([d916527](https://github.com/lrleon/Aleph-w/commit/d91652703dabf748343c74b6cc6a8b1b3f482613))
* **graphs:** Give a node an image in each of the subgraphs of a digraph that reach it ([#314](https://github.com/lrleon/Aleph-w/issues/314)) ([1f8ec6e](https://github.com/lrleon/Aleph-w/commit/1f8ec6ef3275df72a6cb8792611c8cc54b86bcf2))
* **graphs:** Load a digraph with its empty fields, or not at all ([#313](https://github.com/lrleon/Aleph-w/issues/313)) ([d916527](https://github.com/lrleon/Aleph-w/commit/d91652703dabf748343c74b6cc6a8b1b3f482613))
* **graphs:** Refuse a NUL character in the labels and the ids of DOT files ([#313](https://github.com/lrleon/Aleph-w/issues/313)) ([d916527](https://github.com/lrleon/Aleph-w/commit/d91652703dabf748343c74b6cc6a8b1b3f482613))
* **graphs:** Refuse in Xml_Graph an arc whose ends are no nodes ([#313](https://github.com/lrleon/Aleph-w/issues/313)) ([d916527](https://github.com/lrleon/Aleph-w/commit/d91652703dabf748343c74b6cc6a8b1b3f482613))
* **paths:** Find the minimum mean cycle in spite of floating weights that lie on no cycle ([#314](https://github.com/lrleon/Aleph-w/issues/314)) ([1f8ec6e](https://github.com/lrleon/Aleph-w/commit/1f8ec6ef3275df72a6cb8792611c8cc54b86bcf2))
* **paths:** Take in A* the distance of float coordinates that are far apart ([#314](https://github.com/lrleon/Aleph-w/issues/314)) ([1f8ec6e](https://github.com/lrleon/Aleph-w/commit/1f8ec6ef3275df72a6cb8792611c8cc54b86bcf2))
* **paths:** Throw overflow_error for a path whose floating cost does not fit in its type ([#314](https://github.com/lrleon/Aleph-w/issues/314)) ([1f8ec6e](https://github.com/lrleon/Aleph-w/commit/1f8ec6ef3275df72a6cb8792611c8cc54b86bcf2))
* **planarity:** Give each node a place of its own in the drawing ([#313](https://github.com/lrleon/Aleph-w/issues/313)) ([d916527](https://github.com/lrleon/Aleph-w/commit/d91652703dabf748343c74b6cc6a8b1b3f482613))
* **trees:** Write a single quote for a double one in the texts for graphpic and ntreepic ([#313](https://github.com/lrleon/Aleph-w/issues/313)) ([d916527](https://github.com/lrleon/Aleph-w/commit/d91652703dabf748343c74b6cc6a8b1b3f482613))

## [7.12.0](https://github.com/lrleon/Aleph-w/compare/v7.11.2...v7.12.0) (2026-12-28)


### Bug Fixes

* Count arrays, pointer tables and primes past 32 bits ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **examples:** Draw trees again with btreepic ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **graph:** Index the matrices of graphs of 46,341 nodes or more ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **graph:** Keep the position of an arc in a std::ptrdiff_t ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **graph:** Reject a digraph in Compute_Cut_Nodes ([1ad0b64](https://github.com/lrleon/Aleph-w/commit/1ad0b640a9459058dde51950ced283a6a71f5976))
* **graph:** Reject a digraph in the bipartitions and their matchings ([1ad0b64](https://github.com/lrleon/Aleph-w/commit/1ad0b640a9459058dde51950ced283a6a71f5976))
* **hash:** Do not hash the address of a buffer given with its length ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **hash:** Do not read before an open table when prev() comes back from its end ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **iterators:** Keep the position true after every move ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **iterators:** Keep the positions in a std::ptrdiff_t ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **sort:** Compare the thresholds of the sorts without mixing signs ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **sort:** Index the sorts and the searches with std::ptrdiff_t ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **treap:** Put the equal keys of split_key_dup() in the first tree ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Count the nodes of a tree without recursion ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Give the number of keys as the position after end() ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Give the position of a ranked iterator without a key ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Keep in dup every repeated node of a union of trees ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Keep the order of the keys in join() with repeated keys ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Keep the positions of the trees with rank past 32 bits ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Look for the key of a leaf when a tree is built ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Refuse a random tree with more than 2^32 nodes ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Share the insertion and removal of the randomized trees ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Split and join the ranked balanced trees in one way down ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Take the recursion out of the functions on binary trees ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Take the recursion out of the functions on ranked trees ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))


### Performance Improvements

* **trees:** Choose the next node of a balanced tree without a jump ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Do not count the nodes of a DynSetTree again ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Go down to a key only once in the trees with counters ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Select the node of a position without a jump ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))
* **trees:** Split a ranked tree by key going down only once ([#309](https://github.com/lrleon/Aleph-w/issues/309)) ([60a7a00](https://github.com/lrleon/Aleph-w/commit/60a7a00c750c772e7c566ded784aef1c64f5279b))

## [7.11.2](https://github.com/lrleon/Aleph-w/compare/v7.11.1...v7.11.2) (2026-12-28)


### Bug Fixes

* Detect ranges and coroutines with MSVC by their feature macros ([#293](https://github.com/lrleon/Aleph-w/issues/293)) ([00f0b5f](https://github.com/lrleon/Aleph-w/commit/00f0b5fbedc3fa2b45e6aa71343d5430e8016e3d))
* **flow:** Add up the commodities beyond a narrow integer type ([#305](https://github.com/lrleon/Aleph-w/issues/305)) ([9337d11](https://github.com/lrleon/Aleph-w/commit/9337d1147657f8b13ced1a98440ac1d0e6b15681))
* **flow:** Add up the cost of an integer flow in 128 bits ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Add up the costs of a min-cost flow in long long ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Add up the lower bounds of each node apart in a circulation ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Check node capacities against the flows of the arcs ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Check the flows of a node exactly with an integer flow ([#304](https://github.com/lrleon/Aleph-w/issues/304)) ([bbad3b7](https://github.com/lrleon/Aleph-w/commit/bbad3b726bd212498cf5491d7d8965b6762e2781))
* **flow:** Check the sums of the successive shortest paths ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Copy and swap a network with its commodities ([#290](https://github.com/lrleon/Aleph-w/issues/290)) ([1aeff95](https://github.com/lrleon/Aleph-w/commit/1aeff95e7c704b240235b34e8eee39b8284cba0a))
* **flow:** Copy networks with their limits and their active nodes ([#305](https://github.com/lrleon/Aleph-w/issues/305)) ([9337d11](https://github.com/lrleon/Aleph-w/commit/9337d1147657f8b13ced1a98440ac1d0e6b15681))
* **flow:** Count a question once for each respondent ([#301](https://github.com/lrleon/Aleph-w/issues/301)) ([c02e051](https://github.com/lrleon/Aleph-w/commit/c02e05162d668844f50e12552e929e21a21b4069))
* **flow:** Decompose a flow whole, also the cycles behind a node without a way out ([#305](https://github.com/lrleon/Aleph-w/issues/305)) ([9337d11](https://github.com/lrleon/Aleph-w/commit/9337d1147657f8b13ced1a98440ac1d0e6b15681))
* **flow:** Do not negate the least cost in the cycle canceling ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** End the capacity scaling when the source is the sink ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** End the decomposition of a flow with an infinite cycle ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Find a minimum cut in spite of rounding and of paths of infinite capacity ([#305](https://github.com/lrleon/Aleph-w/issues/305)) ([9337d11](https://github.com/lrleon/Aleph-w/commit/9337d1147657f8b13ced1a98440ac1d0e6b15681))
* **flow:** Find the maximum flow of the preflows with capacities beside the limits of an integer type ([#304](https://github.com/lrleon/Aleph-w/issues/304)) ([bbad3b7](https://github.com/lrleon/Aleph-w/commit/bbad3b726bd212498cf5491d7d8965b6762e2781))
* **flow:** Find the maximum flow of the preflows with huge arcs out of the source, in floating types ([#304](https://github.com/lrleon/Aleph-w/issues/304)) ([bbad3b7](https://github.com/lrleon/Aleph-w/commit/bbad3b726bd212498cf5491d7d8965b6762e2781))
* **flow:** Forget the last answer in the lists of unfeasible nodes ([#305](https://github.com/lrleon/Aleph-w/issues/305)) ([9337d11](https://github.com/lrleon/Aleph-w/commit/9337d1147657f8b13ced1a98440ac1d0e6b15681))
* **flow:** Generate an empty network of size zero ([#301](https://github.com/lrleon/Aleph-w/issues/301)) ([c02e051](https://github.com/lrleon/Aleph-w/commit/c02e05162d668844f50e12552e929e21a21b4069))
* **flow:** Generate networks with one source and one sink ([#301](https://github.com/lrleon/Aleph-w/issues/301)) ([c02e051](https://github.com/lrleon/Aleph-w/commit/c02e05162d668844f50e12552e929e21a21b4069))
* **flow:** Give a random network no negative size nor capacity ([#301](https://github.com/lrleon/Aleph-w/issues/301)) ([c02e051](https://github.com/lrleon/Aleph-w/commit/c02e05162d668844f50e12552e929e21a21b4069))
* **flow:** Give the flow of several sources in the flow statistics ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Give the infinite slack of a path of infinite capacity ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Give the preflows the right heights and keep the arc cookies ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Judge a circulation by each of its nodes ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Judge a sum of a circulation when it is whole ([#301](https://github.com/lrleon/Aleph-w/issues/301)) ([c02e051](https://github.com/lrleon/Aleph-w/commit/c02e05162d668844f50e12552e929e21a21b4069))
* **flow:** Judge a transportation by each supply and demand ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Judge a transshipment by each of its nodes ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Judge what a node lacks by the numbers that surround it, in circulations and transshipments ([#305](https://github.com/lrleon/Aleph-w/issues/305)) ([9337d11](https://github.com/lrleon/Aleph-w/commit/9337d1147657f8b13ced1a98440ac1d0e6b15681))
* **flow:** Keep a costly prerequisite with its project ([#301](https://github.com/lrleon/Aleph-w/issues/301)) ([c02e051](https://github.com/lrleon/Aleph-w/commit/c02e05162d668844f50e12552e929e21a21b4069))
* **flow:** Keep the costs when a commodity is added ([#290](https://github.com/lrleon/Aleph-w/issues/290)) ([1aeff95](https://github.com/lrleon/Aleph-w/commit/1aeff95e7c704b240235b34e8eee39b8284cba0a))
* **flow:** Keep the flow of a network in its super source and super sink ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Let out a failure of the lists of the neighbors of a node ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Let the cost of a commodity through an arc be 0 ([#290](https://github.com/lrleon/Aleph-w/issues/290)) ([1aeff95](https://github.com/lrleon/Aleph-w/commit/1aeff95e7c704b240235b34e8eee39b8284cba0a))
* **flow:** Let the preflow residual filter take back infinite arcs ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Make random networks with costs, and keep integer capacities within their bounds ([#305](https://github.com/lrleon/Aleph-w/issues/305)) ([9337d11](https://github.com/lrleon/Aleph-w/commit/9337d1147657f8b13ced1a98440ac1d0e6b15681))
* **flow:** Reach the maximum flow with hlpp_maximum_flow() from a network that has a flow ([#305](https://github.com/lrleon/Aleph-w/issues/305)) ([9337d11](https://github.com/lrleon/Aleph-w/commit/9337d1147657f8b13ced1a98440ac1d0e6b15681))
* **flow:** Read each demand of a transshipment once ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Refuse a node without its info in the public helpers ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Refuse the DIMACS files that are cut or that say something else ([#307](https://github.com/lrleon/Aleph-w/issues/307)) ([c364ae7](https://github.com/lrleon/Aleph-w/commit/c364ae77215d6e0e6fb7021785e871ecc2661836))
* **flow:** Refuse the least integer as a demand of a node ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Reject a DIMACS capacity that does not fit in the network ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **flow:** Remake the auxiliary network when a supply changes ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Say that a demand without arcs is infeasible ([#290](https://github.com/lrleon/Aleph-w/issues/290)) ([1aeff95](https://github.com/lrleon/Aleph-w/commit/1aeff95e7c704b240235b34e8eee39b8284cba0a))
* **flow:** Solve multicommodity networks with loops or sorted arcs ([#290](https://github.com/lrleon/Aleph-w/issues/290)) ([1aeff95](https://github.com/lrleon/Aleph-w/commit/1aeff95e7c704b240235b34e8eee39b8284cba0a))
* **flow:** Start a transshipment from zero flow ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Start the auxiliary network of node capacities with its flow ([#291](https://github.com/lrleon/Aleph-w/issues/291)) ([4c8540d](https://github.com/lrleon/Aleph-w/commit/4c8540d6f28c86213c98a88e453d923a8526cec3))
* **flow:** Take an unsigned reduced cost that fits ([#301](https://github.com/lrleon/Aleph-w/issues/301)) ([c02e051](https://github.com/lrleon/Aleph-w/commit/c02e05162d668844f50e12552e929e21a21b4069))
* **flow:** Take the projects by their ids, as documented ([#301](https://github.com/lrleon/Aleph-w/issues/301)) ([c02e051](https://github.com/lrleon/Aleph-w/commit/c02e05162d668844f50e12552e929e21a21b4069))
* **flow:** Throw for a floating potential beyond its type ([#294](https://github.com/lrleon/Aleph-w/issues/294)) ([e290636](https://github.com/lrleon/Aleph-w/commit/e29063647fe7db8fe4b9a3b9b0a41e018ff8ba1a))
* **flow:** Throw if the file of an export cannot be opened ([#307](https://github.com/lrleon/Aleph-w/issues/307)) ([c364ae7](https://github.com/lrleon/Aleph-w/commit/c364ae77215d6e0e6fb7021785e871ecc2661836))
* **flow:** Throw overflow_error if the maximum flow of a preflow does not fit in its type ([#304](https://github.com/lrleon/Aleph-w/issues/304)) ([bbad3b7](https://github.com/lrleon/Aleph-w/commit/bbad3b726bd212498cf5491d7d8965b6762e2781))
* **flow:** Write an infinite capacity in JSON as null ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **flow:** Write the numbers of a network without the global locale ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **graph:** Assign an index of incoming arcs whole or not at all ([#298](https://github.com/lrleon/Aleph-w/issues/298)) ([a190ccf](https://github.com/lrleon/Aleph-w/commit/a190ccfd62599dd585c7e24e4f39916753353950))
* **graph:** Compare two graphs alike in both orders, with parallel arcs ([#298](https://github.com/lrleon/Aleph-w/issues/298)) ([a190ccf](https://github.com/lrleon/Aleph-w/commit/a190ccfd62599dd585c7e24e4f39916753353950))
* **graph:** Compute the transitive closure right on a matrix already used ([#300](https://github.com/lrleon/Aleph-w/issues/300)) ([f7c77bb](https://github.com/lrleon/Aleph-w/commit/f7c77bb392f994490a600d20b512f1bbfa357fe2))
* **graph:** Copy a graph whose nodes have a NaN or data without an operator == ([#289](https://github.com/lrleon/Aleph-w/issues/289)) ([a05fa14](https://github.com/lrleon/Aleph-w/commit/a05fa14d403175898f1135956f19c039e068f7cb))
* **graph:** Copy and assign the matrices of a graph with their filter ([#300](https://github.com/lrleon/Aleph-w/issues/300)) ([f7c77bb](https://github.com/lrleon/Aleph-w/commit/f7c77bb392f994490a600d20b512f1bbfa357fe2))
* **graph:** Count neighbors, and not arcs, in the vertex connectivity ([#302](https://github.com/lrleon/Aleph-w/issues/302)) ([9a1d350](https://github.com/lrleon/Aleph-w/commit/9a1d350aef8a59152e6bf0d13ddd82101162a4f9))
* **graph:** Count only the shown nodes in the conditions of Hamilton ([#297](https://github.com/lrleon/Aleph-w/issues/297)) ([6642d7e](https://github.com/lrleon/Aleph-w/commit/6642d7eec15a481a8f9ada2e3f0cb487fc29da98))
* **graph:** Count the visit that stops a breadth-first traversal ([#296](https://github.com/lrleon/Aleph-w/issues/296)) ([33ebe29](https://github.com/lrleon/Aleph-w/commit/33ebe294a57801fab5d5ce040bcc4166548bd781))
* **graph:** Do not free what Bellman_Ford finds in the cookies if an allocation fails ([#289](https://github.com/lrleon/Aleph-w/issues/289)) ([a05fa14](https://github.com/lrleon/Aleph-w/commit/a05fa14d403175898f1135956f19c039e068f7cb))
* **graph:** Do not let a graph swap with a digraph, nor a move break it ([#303](https://github.com/lrleon/Aleph-w/issues/303)) ([e9f0efe](https://github.com/lrleon/Aleph-w/commit/e9f0efe87ddb2814966b3e76bbb895bca41bc7db))
* **graph:** Do not take the cookies of another algorithm for the images of build_subgraph() ([#289](https://github.com/lrleon/Aleph-w/issues/289)) ([a05fa14](https://github.com/lrleon/Aleph-w/commit/a05fa14d403175898f1135956f19c039e068f7cb))
* **graph:** Empty the lists of results of the blocks and of the cut graph ([#306](https://github.com/lrleon/Aleph-w/issues/306)) ([307e764](https://github.com/lrleon/Aleph-w/commit/307e764c1085d5388dfdbd91bfd7561eabbc26aa))
* **graph:** Escape the quotes of a label in DOT ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **graph:** Find minimum cuts of Stoer-Wagner with great weights ([#302](https://github.com/lrleon/Aleph-w/issues/302)) ([9a1d350](https://github.com/lrleon/Aleph-w/commit/9a1d350aef8a59152e6bf0d13ddd82101162a4f9))
* **graph:** Find no cut in a graph of one node with loops ([#302](https://github.com/lrleon/Aleph-w/issues/302)) ([9a1d350](https://github.com/lrleon/Aleph-w/commit/9a1d350aef8a59152e6bf0d13ddd82101162a4f9))
* **graph:** Find the path of one node from a node to itself ([#296](https://github.com/lrleon/Aleph-w/issues/296)) ([33ebe29](https://github.com/lrleon/Aleph-w/commit/33ebe294a57801fab5d5ce040bcc4166548bd781))
* **graph:** Finish the job of a Cookie_Guard or a Cookie_Saver that is move-assigned, on its own graph ([#286](https://github.com/lrleon/Aleph-w/issues/286)) ([1689640](https://github.com/lrleon/Aleph-w/commit/1689640eb8d5c46b76aa9c775a2c40d1356b66d0))
* **graph:** Give back the cookies that the connectivities, the minimum cuts, the bipartite matchings and the canceling of cycles only work with ([#286](https://github.com/lrleon/Aleph-w/issues/286)) ([1689640](https://github.com/lrleon/Aleph-w/commit/1689640eb8d5c46b76aa9c775a2c40d1356b66d0))
* **graph:** Give no arc for the last node of a path ([#303](https://github.com/lrleon/Aleph-w/issues/303)) ([e9f0efe](https://github.com/lrleon/Aleph-w/commit/e9f0efe87ddb2814966b3e76bbb895bca41bc7db))
* **graph:** Give the cycle of Tarjan by the arcs that the filter shows ([#297](https://github.com/lrleon/Aleph-w/issues/297)) ([6642d7e](https://github.com/lrleon/Aleph-w/commit/6642d7eec15a481a8f9ada2e3f0cb487fc29da98))
* **graph:** Give the filter that the post-dominators use ([#297](https://github.com/lrleon/Aleph-w/issues/297)) ([6642d7e](https://github.com/lrleon/Aleph-w/commit/6642d7eec15a481a8f9ada2e3f0cb487fc29da98))
* **graph:** Give the neighbors of a digraph in both directions, each one once ([#306](https://github.com/lrleon/Aleph-w/issues/306)) ([307e764](https://github.com/lrleon/Aleph-w/commit/307e764c1085d5388dfdbd91bfd7561eabbc26aa))
* **graph:** Give the node that an index has for a repeated key ([#298](https://github.com/lrleon/Aleph-w/issues/298)) ([a190ccf](https://github.com/lrleon/Aleph-w/commit/a190ccfd62599dd585c7e24e4f39916753353950))
* **graph:** Keep a graph and its indexes in step without memory ([#298](https://github.com/lrleon/Aleph-w/issues/298)) ([a190ccf](https://github.com/lrleon/Aleph-w/commit/a190ccfd62599dd585c7e24e4f39916753353950))
* **graph:** Keep no entry of the former graph in a Matrix_Graph ([#300](https://github.com/lrleon/Aleph-w/issues/300)) ([f7c77bb](https://github.com/lrleon/Aleph-w/commit/f7c77bb392f994490a600d20b512f1bbfa357fe2))
* **graph:** Keep the cookies of a graph if its mapped copy fails ([#289](https://github.com/lrleon/Aleph-w/issues/289)) ([a05fa14](https://github.com/lrleon/Aleph-w/commit/a05fa14d403175898f1135956f19c039e068f7cb))
* **graph:** Keep the extreme points of a plane in its copies ([#303](https://github.com/lrleon/Aleph-w/issues/303)) ([e9f0efe](https://github.com/lrleon/Aleph-w/commit/e9f0efe87ddb2814966b3e76bbb895bca41bc7db))
* **graph:** Keep the positions of the nodes, and the kind of the graph, in copies and moves ([#306](https://github.com/lrleon/Aleph-w/issues/306)) ([307e764](https://github.com/lrleon/Aleph-w/commit/307e764c1085d5388dfdbd91bfd7561eabbc26aa))
* **graph:** Leave a path as it was if a node does not go in ([#303](https://github.com/lrleon/Aleph-w/issues/303)) ([e9f0efe](https://github.com/lrleon/Aleph-w/commit/e9f0efe87ddb2814966b3e76bbb895bca41bc7db))
* **graph:** Leave out of Graphviz the arcs to a node that SN hides ([#297](https://github.com/lrleon/Aleph-w/issues/297)) ([6642d7e](https://github.com/lrleon/Aleph-w/commit/6642d7eec15a481a8f9ada2e3f0cb487fc29da98))
* **graph:** Let a path built without a graph take one ([#297](https://github.com/lrleon/Aleph-w/issues/297)) ([6642d7e](https://github.com/lrleon/Aleph-w/commit/6642d7eec15a481a8f9ada2e3f0cb487fc29da98))
* **graph:** Let out what the copy of the data of a node throws in inter_copy_graph() ([#289](https://github.com/lrleon/Aleph-w/issues/289)) ([a05fa14](https://github.com/lrleon/Aleph-w/commit/a05fa14d403175898f1135956f19c039e068f7cb))
* **graph:** Let the two families of graph indexes be included together ([#298](https://github.com/lrleon/Aleph-w/issues/298)) ([a190ccf](https://github.com/lrleon/Aleph-w/commit/a190ccfd62599dd585c7e24e4f39916753353950))
* **graph:** Load a text of a graph without its last end of line ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **graph:** Mark only the arcs of the tree in the breadth-first trees ([#289](https://github.com/lrleon/Aleph-w/issues/289)) ([a05fa14](https://github.com/lrleon/Aleph-w/commit/a05fa14d403175898f1135956f19c039e068f7cb))
* **graph:** Read the ends of an XML arc by name, and an element once ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **graph:** Run Dijkstra and A* with Out_Iterator and In_Iterator ([#308](https://github.com/lrleon/Aleph-w/issues/308)) ([c852ec1](https://github.com/lrleon/Aleph-w/commit/c852ec15a85b9d3e8ab94e8d7a07729ae44ed7e2))
* **graph:** Set to nullptr the cookies of the arcs out of the tree in Kruskal and in the breadth-first trees ([#289](https://github.com/lrleon/Aleph-w/issues/289)) ([a05fa14](https://github.com/lrleon/Aleph-w/commit/a05fa14d403175898f1135956f19c039e068f7cb))
* **graph:** Subtract integer coordinates exactly in the A* heuristics ([#296](https://github.com/lrleon/Aleph-w/issues/296)) ([33ebe29](https://github.com/lrleon/Aleph-w/commit/33ebe294a57801fab5d5ce040bcc4166548bd781))
* **graph:** Take a lambda without captures or a pointer to a function as a deleter of Cookie_Guard and of Cookie_Saver ([#286](https://github.com/lrleon/Aleph-w/issues/286)) ([1689640](https://github.com/lrleon/Aleph-w/commit/1689640eb8d5c46b76aa9c775a2c40d1356b66d0))
* **graph:** Take the subgraph of the shown nodes in the Euler tests ([#297](https://github.com/lrleon/Aleph-w/issues/297)) ([6642d7e](https://github.com/lrleon/Aleph-w/commit/6642d7eec15a481a8f9ada2e3f0cb487fc29da98))
* **graph:** Throw if a graph cannot be saved to its stream ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **graph:** Visit depth-first in Graph_Traverse_DFS ([#296](https://github.com/lrleon/Aleph-w/issues/296)) ([33ebe29](https://github.com/lrleon/Aleph-w/commit/33ebe294a57801fab5d5ce040bcc4166548bd781))
* **graph:** Write in DOT the nodes that only the arcs name ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **graph:** Write no control character in the XML of a planarity certificate ([#299](https://github.com/lrleon/Aleph-w/issues/299)) ([6b83bcc](https://github.com/lrleon/Aleph-w/commit/6b83bccbeba12ec1f90444fe9712975a50bf8762))
* **graph:** Write valid DOT with any locale and any text, and ask each filter once ([#307](https://github.com/lrleon/Aleph-w/issues/307)) ([c364ae7](https://github.com/lrleon/Aleph-w/commit/c364ae77215d6e0e6fb7021785e871ecc2661836))
* **io:** Give back from the text of a graph the numbers that it had, with any locale ([#307](https://github.com/lrleon/Aleph-w/issues/307)) ([c364ae7](https://github.com/lrleon/Aleph-w/commit/c364ae77215d6e0e6fb7021785e871ecc2661836))
* **paths:** End with an error, and not without an end, when rounding makes a cycle in a path ([#306](https://github.com/lrleon/Aleph-w/issues/306)) ([307e764](https://github.com/lrleon/Aleph-w/commit/307e764c1085d5388dfdbd91bfd7561eabbc26aa))
* **paths:** Give a negative cycle, and not one of cost 0 that rounding lowers, if there is one ([#306](https://github.com/lrleon/Aleph-w/issues/306)) ([307e764](https://github.com/lrleon/Aleph-w/commit/307e764c1085d5388dfdbd91bfd7561eabbc26aa))
* **paths:** Leave the marks and the counters of the graph as they were in Yen and Eppstein ([#306](https://github.com/lrleon/Aleph-w/issues/306)) ([307e764](https://github.com/lrleon/Aleph-w/commit/307e764c1085d5388dfdbd91bfd7561eabbc26aa))
* **planarity:** Write certificates that a reader of XML takes as they are ([#307](https://github.com/lrleon/Aleph-w/issues/307)) ([c364ae7](https://github.com/lrleon/Aleph-w/commit/c364ae77215d6e0e6fb7021785e871ecc2661836))
* **tree:** Give the place of each tree of a forest, and join a tree in a leaf that has others beside ([#306](https://github.com/lrleon/Aleph-w/issues/306)) ([307e764](https://github.com/lrleon/Aleph-w/commit/307e764c1085d5388dfdbd91bfd7561eabbc26aa))


### Performance Improvements

* **flow:** Compute the excess of a node in one pass over its arcs ([#304](https://github.com/lrleon/Aleph-w/issues/304)) ([bbad3b7](https://github.com/lrleon/Aleph-w/commit/bbad3b726bd212498cf5491d7d8965b6762e2781))
* **graph:** Compute the vertex connectivity over one network, with fewer flows ([#302](https://github.com/lrleon/Aleph-w/issues/302)) ([9a1d350](https://github.com/lrleon/Aleph-w/commit/9a1d350aef8a59152e6bf0d13ddd82101162a4f9))
* **graph:** Find the minimum cut of Stoer-Wagner in one run ([#302](https://github.com/lrleon/Aleph-w/issues/302)) ([9a1d350](https://github.com/lrleon/Aleph-w/commit/9a1d350aef8a59152e6bf0d13ddd82101162a4f9))
* **graph:** Keep the arcs of a depth-first traversal in an array ([#296](https://github.com/lrleon/Aleph-w/issues/296)) ([33ebe29](https://github.com/lrleon/Aleph-w/commit/33ebe294a57801fab5d5ce040bcc4166548bd781))

## [7.11.1](https://github.com/lrleon/Aleph-w/compare/v7.11.0...v7.11.1) (2026-12-20)


### Bug Fixes

* **bitarray:** Keep the array as it was if its union has no memory ([#282](https://github.com/lrleon/Aleph-w/issues/282)) ([e35ba28](https://github.com/lrleon/Aleph-w/commit/e35ba28828dc2097076b84ae883fc9c0e77fde7f))
* **hash:** Give HashMap the operator[] of its table ([#284](https://github.com/lrleon/Aleph-w/issues/284)) ([5db62f8](https://github.com/lrleon/Aleph-w/commit/5db62f8a6c2b48ea84b2fc1da99aa4c5e95a1bf9))
* **hash:** Give jsw_hash() on Windows the hashes of Linux ([#281](https://github.com/lrleon/Aleph-w/issues/281)) ([facd5c9](https://github.com/lrleon/Aleph-w/commit/facd5c93b952af14b2012518d50ecbf1be6e31cb))
* **hash:** Hash a key of 2 GB or more with MurmurHash3 ([#278](https://github.com/lrleon/Aleph-w/issues/278)) ([9b55f71](https://github.com/lrleon/Aleph-w/commit/9b55f711e89005caf8137b9c91d1b7c9b7d185b5))
* **hash:** Hash the text of a std::string_view, not its address ([#280](https://github.com/lrleon/Aleph-w/issues/280)) ([59c136a](https://github.com/lrleon/Aleph-w/commit/59c136af7ab29e431c9e217b520d018442b99bc2))
* **heap:** Do not copy an item whose move constructor is explicit ([#272](https://github.com/lrleon/Aleph-w/issues/272)) ([1234d96](https://github.com/lrleon/Aleph-w/commit/1234d9617a291cff2950dd74fb6cf0a33c41d3a5))
* **heap:** Tell a member's own swap from std::swap() in libstdc++ 16 ([#274](https://github.com/lrleon/Aleph-w/issues/274)) ([551a7a8](https://github.com/lrleon/Aleph-w/commit/551a7a862396dbd615ec9e7ccd778ab62f0d4ff6))
* Keep the fingerprints of Compact_Cuckoo_Filter in one array ([#285](https://github.com/lrleon/Aleph-w/issues/285)) ([60188a5](https://github.com/lrleon/Aleph-w/commit/60188a580dc4844711cca74e6168a06e5e321bb0))
* **sort:** Read no item past the last one in the searches of a container ([#276](https://github.com/lrleon/Aleph-w/issues/276)) ([553af3b](https://github.com/lrleon/Aleph-w/commit/553af3ba756831df141c76b3ad5fc2b8992e13ea))
* **trees:** Count each node once in the free find_position() ([#273](https://github.com/lrleon/Aleph-w/issues/273)) ([86781e1](https://github.com/lrleon/Aleph-w/commit/86781e114be805ec679ac5a68798357e5ba77fb3))
* **trees:** Do what find_position() promises for a missing key ([#279](https://github.com/lrleon/Aleph-w/issues/279)) ([47ce9e5](https://github.com/lrleon/Aleph-w/commit/47ce9e544f205c90f6141e839475ed68d334d3d1))
* **trees:** Throw overflow_error past the last node of a Treap_Rk ([#283](https://github.com/lrleon/Aleph-w/issues/283)) ([9cc7e6e](https://github.com/lrleon/Aleph-w/commit/9cc7e6e104d8c9ba71927b5a43a750d2f145c8ed))


### Performance Improvements

* **heap:** Move a hole through the items that own nothing ([#270](https://github.com/lrleon/Aleph-w/issues/270)) ([f5b5e30](https://github.com/lrleon/Aleph-w/commit/f5b5e302972cbfdece5f28dc9767190d0e86f803))

## [7.11.0](https://github.com/lrleon/Aleph-w/compare/v7.10.1...v7.11.0) (2026-12-12)


### Features

* **build:** Build under the rules of strict aliasing ([#261](https://github.com/lrleon/Aleph-w/issues/261)) ([7d4ff92](https://github.com/lrleon/Aleph-w/commit/7d4ff92034de2a945e688c8b09d937ae3ccf0db1))


### Bug Fixes

* **binheap:** Mark the parent link that the heap uses as a node, so that a program built with strict aliasing sees what the heap writes to it ([#257](https://github.com/lrleon/Aleph-w/issues/257)) ([f60db91](https://github.com/lrleon/Aleph-w/commit/f60db918b6b4a416aa132131d07abf71dbbd0d00))
* **bitarray:** Keep the size of a bit array whose assignment fails ([#266](https://github.com/lrleon/Aleph-w/issues/266)) ([84e11bb](https://github.com/lrleon/Aleph-w/commit/84e11bb54d1b8e45dd6cb9f40495c0204191e654))
* **graph:** Keep the low-link value of Tarjan and of the bridges in the cookie as a pointer, instead of writing a long over it ([#257](https://github.com/lrleon/Aleph-w/issues/257)) ([f60db91](https://github.com/lrleon/Aleph-w/commit/f60db918b6b4a416aa132131d07abf71dbbd0d00))
* **nodes:** Mark the links that the node accessors give as nodes, so that a program built with strict aliasing sees the writes of the list through them ([#257](https://github.com/lrleon/Aleph-w/issues/257)) ([f60db91](https://github.com/lrleon/Aleph-w/commit/f60db918b6b4a416aa132131d07abf71dbbd0d00))
* **queue:** Let putn() of ArrayQueue grow before it counts its slots ([#265](https://github.com/lrleon/Aleph-w/issues/265)) ([816b6ef](https://github.com/lrleon/Aleph-w/commit/816b6efc33eb7d47c6f3570aea2688fe0ab42064))
* **set:** Answer the operations by position of DynSetSplayRkTree ([#263](https://github.com/lrleon/Aleph-w/issues/263)) ([1a06a3e](https://github.com/lrleon/Aleph-w/commit/1a06a3ec3c8139822ef449d3d78c8fe0c9fb4f79))
* **set:** Throw overflow_error from get_curr() of the iterator of a set on Avl_Tree_Rk, Rb_Tree_Rk or Treap_Rk without current key, instead of reading through a null pointer ([#259](https://github.com/lrleon/Aleph-w/issues/259)) ([a6858c7](https://github.com/lrleon/Aleph-w/commit/a6858c7aa39d0e560eb476f9f2fa87ab181fd0db))
* **splay:** Visit every node in the iterator of the ranked splay tree, also with another comparison and with equivalent keys, and give it end() and reset_last() ([#259](https://github.com/lrleon/Aleph-w/issues/259)) ([a6858c7](https://github.com/lrleon/Aleph-w/commit/a6858c7aa39d0e560eb476f9f2fa87ab181fd0db))


### Performance Improvements

* **array:** Keep an array in registers while it appends and removes ([#265](https://github.com/lrleon/Aleph-w/issues/265)) ([816b6ef](https://github.com/lrleon/Aleph-w/commit/816b6efc33eb7d47c6f3570aea2688fe0ab42064))
* **dynarray:** Copy and fill the blocks of an array in one pass ([#266](https://github.com/lrleon/Aleph-w/issues/266)) ([84e11bb](https://github.com/lrleon/Aleph-w/commit/84e11bb54d1b8e45dd6cb9f40495c0204191e654))
* **iterator:** Advance and read without checks in the STL adapters ([#264](https://github.com/lrleon/Aleph-w/issues/264)) ([4524826](https://github.com/lrleon/Aleph-w/commit/452482670f859181a2e2b10598bbf1e6ddb17318))
* **queue:** Wrap the indices of ArrayQueue with a mask ([#265](https://github.com/lrleon/Aleph-w/issues/265)) ([816b6ef](https://github.com/lrleon/Aleph-w/commit/816b6efc33eb7d47c6f3570aea2688fe0ab42064))
* **splay:** Splay with two pointers and no header node ([#267](https://github.com/lrleon/Aleph-w/issues/267)) ([78ffcf6](https://github.com/lrleon/Aleph-w/commit/78ffcf64c551283027e6f6e9acea63d2b8c9a972))

## [7.10.1](https://github.com/lrleon/Aleph-w/compare/v7.10.0...v7.10.1) (2026-12-07)


### Bug Fixes

* **htlist:** Free the nodes of DynList without breaking strict aliasing ([#253](https://github.com/lrleon/Aleph-w/issues/253)) ([416a7eb](https://github.com/lrleon/Aleph-w/commit/416a7eb75002509aad41adf4ab00255c850ae5f9))

## [7.10.0](https://github.com/lrleon/Aleph-w/compare/v7.9.0...v7.10.0) (2026-12-01)


### Features

* **matrix:** Take the columns of a Packed_Matrix from an array ([#250](https://github.com/lrleon/Aleph-w/issues/250)) ([de6ad7b](https://github.com/lrleon/Aleph-w/commit/de6ad7b47c8f4fea442ac62bb76af4815effdc2c))


### Bug Fixes

* **matrix:** Let a Packed_Row have more than 256 columns with Clang ([#250](https://github.com/lrleon/Aleph-w/issues/250)) ([de6ad7b](https://github.com/lrleon/Aleph-w/commit/de6ad7b47c8f4fea442ac62bb76af4815effdc2c))

## [7.9.0](https://github.com/lrleon/Aleph-w/compare/v7.8.6...v7.9.0) (2026-12-01)


### Features

* **matrix:** Add Packed_Matrix, a matrix whose columns are bit fields ([#245](https://github.com/lrleon/Aleph-w/issues/245)) ([9622a48](https://github.com/lrleon/Aleph-w/commit/9622a485e25846b073ad3067415a911b1c47d0c8))
* **random:** Add Random_Source, on SplitMix64 or the Mersenne Twister ([fec3761](https://github.com/lrleon/Aleph-w/commit/fec376106ed7ea283d72f6ea5d7720f9f4da227f))


### Bug Fixes

* **bitarray:** Allocate every byte in BitArray::reserve() ([#248](https://github.com/lrleon/Aleph-w/issues/248)) ([30598a4](https://github.com/lrleon/Aleph-w/commit/30598a46a3ce7093f86a4c76a94316b2d6bfee89))
* **bitarray:** Assert that the fast access of a BitArray stays below its size ([#248](https://github.com/lrleon/Aleph-w/issues/248)) ([30598a4](https://github.com/lrleon/Aleph-w/commit/30598a46a3ce7093f86a4c76a94316b2d6bfee89))
* Build and move a linear hash table without allocating ([cfeccfd](https://github.com/lrleon/Aleph-w/commit/cfeccfd8da9ede50d399f87070014298e606e1a4))
* Build, copy and move the randomized structures without allocating ([fec3761](https://github.com/lrleon/Aleph-w/commit/fec376106ed7ea283d72f6ea5d7720f9f4da227f))
* **dynsettree:** Reuse the room of the nodes in the arena of a set ([#248](https://github.com/lrleon/Aleph-w/issues/248)) ([30598a4](https://github.com/lrleon/Aleph-w/commit/30598a46a3ce7093f86a4c76a94316b2d6bfee89))
* **htlist:** Let Snodenc::get_first() compile ([#248](https://github.com/lrleon/Aleph-w/issues/248)) ([30598a4](https://github.com/lrleon/Aleph-w/commit/30598a46a3ce7093f86a4c76a94316b2d6bfee89))
* Let a Splay_Tree_Rk_Vtl insert, search and remove nodes ([cfeccfd](https://github.com/lrleon/Aleph-w/commit/cfeccfd8da9ede50d399f87070014298e606e1a4))
* Let the move assignment of a Random_Set throw what the swap of its items does ([cfeccfd](https://github.com/lrleon/Aleph-w/commit/cfeccfd8da9ede50d399f87070014298e606e1a4))
* Move a set on a tree without building a key or a comparison ([cfeccfd](https://github.com/lrleon/Aleph-w/commit/cfeccfd8da9ede50d399f87070014298e606e1a4))
* Stop copying an Avl_Tree, an Avl_Tree_Rk or a splay tree that is moved ([cfeccfd](https://github.com/lrleon/Aleph-w/commit/cfeccfd8da9ede50d399f87070014298e606e1a4))


### Performance Improvements

* Make the directory of a DynArray when it first writes ([cfeccfd](https://github.com/lrleon/Aleph-w/commit/cfeccfd8da9ede50d399f87070014298e606e1a4))

### Deprecated

* `rng()` of `Treap`, `Treap_Rk`, `Rand_Tree`, `SkipList`, `DynSkipList`, `Random_Set` and `Interval_Tree`: on a structure that was given no seed it makes a Mersenne Twister of some 2,500 bytes, from which the structure draws from then on; use `random_source()`. Removal in 8.0.0; see `docs/release-notes/7.9.0.md`.

## [7.8.6](https://github.com/lrleon/Aleph-w/compare/v7.8.5...v7.8.6) (2026-11-27)


### Bug Fixes

* **flow:** Forget the super nodes that leave a Net_Sup_Dem_Graph: after an assignment, a swap() or a move through a reference to Net_Graph, a remove_node() of one of them, clear_graph() or a copy_graph() into the network, free_aux_net() and is_feasible() used nodes that the network no longer had ([#240](https://github.com/lrleon/Aleph-w/issues/240)) ([0a39117](https://github.com/lrleon/Aleph-w/commit/0a39117d82b964a1b22c6715d8444f60ea9d2782))
* **flow:** List every supply and demand in non_feasible_nodes() when a super node is missing: in a network that only supplies or only demands it gave two empty lists, after a flow, while is_feasible() said that nothing was shipped ([#240](https://github.com/lrleon/Aleph-w/issues/240)) ([0a39117](https://github.com/lrleon/Aleph-w/commit/0a39117d82b964a1b22c6715d8444f60ea9d2782))
* **flow:** Refuse a stale auxiliary network in Net_Cap_Graph::update() ([#238](https://github.com/lrleon/Aleph-w/issues/238)) ([8eaf12f](https://github.com/lrleon/Aleph-w/commit/8eaf12f67ef630e8252c343fc637a141d63bc764))

## [7.8.5](https://github.com/lrleon/Aleph-w/compare/v7.8.4...v7.8.5) (2026-11-26)


### Bug Fixes

* **filter:** Give the remainder bit that it asks for to a rate just under a power of two, in from_capacity() and estimate() of the quotient filters, which rounded it to the power and gave a filter of a rate above the one asked ([#233](https://github.com/lrleon/Aleph-w/issues/233)) ([e47bc63](https://github.com/lrleon/Aleph-w/commit/e47bc6350656d9ecdcba1d0a4b4d07309742b414))
* **filter:** Keep every item when two quotient filters are merged: merge() of Compact_Quotient_Filter dropped without a word the items that did not fit, and the filter then denied items that it had taken; the two filters now take all the items or throw and stay as they were ([#233](https://github.com/lrleon/Aleph-w/issues/233)) ([e47bc63](https://github.com/lrleon/Aleph-w/commit/e47bc6350656d9ecdcba1d0a4b4d07309742b414))
* **filter:** Refuse in Bloom_Filter::estimate() a probability that is not a number, with invalid_argument, where it gave a filter of 2^63 bits ([#235](https://github.com/lrleon/Aleph-w/issues/235)) ([592f792](https://github.com/lrleon/Aleph-w/commit/592f792d5eac1a55e97d36e2513e196c34eb20b0))
* **filter:** Refuse in from_capacity() and estimate() of the quotient filters a count of items and a rate that no filter has, which gave a filter with fewer slots than items, or with another rate ([#233](https://github.com/lrleon/Aleph-w/issues/233)) ([e47bc63](https://github.com/lrleon/Aleph-w/commit/e47bc6350656d9ecdcba1d0a4b4d07309742b414))
* **filter:** Refuse in the cuckoo filters and in Bloom_Filter::estimate() a count of items whose buckets or bits a size_t does not count, with overflow_error, where a filter of one bucket was built ([#235](https://github.com/lrleon/Aleph-w/issues/235)) ([592f792](https://github.com/lrleon/Aleph-w/commit/592f792d5eac1a55e97d36e2513e196c34eb20b0))
* **filter:** Take again an item that a full quotient filter holds, in insert() of Compact_Quotient_Filter and in merge() of Quotient_Filter, which threw overflow_error for it ([#233](https://github.com/lrleon/Aleph-w/issues/233)) ([e47bc63](https://github.com/lrleon/Aleph-w/commit/e47bc6350656d9ecdcba1d0a4b4d07309742b414))
* **functional:** Convert each item once in maps&lt;R&gt;() without an operation, in the containers of the mixins, where it went to R, back and to R again; copy it once in maps(), where it was copied and moved; and let the copy of an item throw there instead of ending the program ([#233](https://github.com/lrleon/Aleph-w/issues/233)) ([e47bc63](https://github.com/lrleon/Aleph-w/commit/e47bc6350656d9ecdcba1d0a4b4d07309742b414))
* **graph:** Look in In_Iterator of a digraph and in the filter of the arcs that Kruskal paints at the call of the arc filter that they make, and let end() of Digraph_Iterator throw what its filter throws, where they ended the program ([#235](https://github.com/lrleon/Aleph-w/issues/235)) ([592f792](https://github.com/lrleon/Aleph-w/commit/592f792d5eac1a55e97d36e2513e196c34eb20b0))
* **heap:** Sort with heapsort() and faster_heapsort() without a pointer to one item before the array ([#235](https://github.com/lrleon/Aleph-w/issues/235)) ([592f792](https://github.com/lrleon/Aleph-w/commit/592f792d5eac1a55e97d36e2513e196c34eb20b0))
* Let the conversion to bool of what a comparison or a filter returns throw where it is a condition, in the trees of intervals, the filtered iterators of the graphs and of the containers, Kruskal, the searches, the sorts and the functors that compare by default, as Aleph::less, which ended the program ([#235](https://github.com/lrleon/Aleph-w/issues/235)) ([592f792](https://github.com/lrleon/Aleph-w/commit/592f792d5eac1a55e97d36e2513e196c34eb20b0))
* Refuse in Static_Event_Table, Simplex and the hash tables a size whose bytes do not fit in a size_t, with overflow_error, where new[] was left to ask the allocator for the largest size_t ([#235](https://github.com/lrleon/Aleph-w/issues/235)) ([592f792](https://github.com/lrleon/Aleph-w/commit/592f792d5eac1a55e97d36e2513e196c34eb20b0))

## [7.8.4](https://github.com/lrleon/Aleph-w/compare/v7.8.3...v7.8.4) (2026-11-25)


### Bug Fixes

* **filter:** Keep the items of a quotient filter when another one is removed: remove() of Quotient_Filter and of Compact_Quotient_Filter left the filter denying items that it held, or looping for ever ([#230](https://github.com/lrleon/Aleph-w/issues/230)) ([93c2729](https://github.com/lrleon/Aleph-w/commit/93c27297cb862c78b4c96ce2cc389b1d9f86cd85))


### Performance Improvements

* Copy each item once, with no move, in keys(), values() and items() of the maps, the lists and the mixins ([#230](https://github.com/lrleon/Aleph-w/issues/230)) ([93c2729](https://github.com/lrleon/Aleph-w/commit/93c27297cb862c78b4c96ce2cc389b1d9f86cd85))
* **filter:** Read and write the slots of the quotient filters without checks, which their constructors make needless: from 8 to 48 % fewer instructions in insert(), contains() and remove() ([#230](https://github.com/lrleon/Aleph-w/issues/230)) ([93c2729](https://github.com/lrleon/Aleph-w/commit/93c27297cb862c78b4c96ce2cc389b1d9f86cd85))
* **opBinTree:** Read with no check the entries that build_optimal_tree() wrote before: 37 to 60 % fewer instructions ([#230](https://github.com/lrleon/Aleph-w/issues/230)) ([93c2729](https://github.com/lrleon/Aleph-w/commit/93c27297cb862c78b4c96ce2cc389b1d9f86cd85))

## [7.8.3](https://github.com/lrleon/Aleph-w/compare/v7.8.2...v7.8.3) (2026-11-24)


### Bug Fixes

* **hash:** Delete the copy of a LinearHashTable, which shared the buckets of the other table, so that destroying one of the two freed those that the other one still held ([#225](https://github.com/lrleon/Aleph-w/issues/225)) ([53125e6](https://github.com/lrleon/Aleph-w/commit/53125e6fd931de35ee0bb5803a708bba6ee96b8f))
* **hash:** Swap through its copies a comparator that can be copied and not moved in ODhashTable, OLhashTable and the linear tables, whose swap() and move assignment did not compile with it, nor the moves of DynSetLinHash ([#225](https://github.com/lrleon/Aleph-w/issues/225)) ([53125e6](https://github.com/lrleon/Aleph-w/commit/53125e6fd931de35ee0bb5803a708bba6ee96b8f))
* **tree:** Let a tree or a binary heap built by default, or from a comparison, throw what the default construction or the copy of the comparison throws, instead of ending the program ([#225](https://github.com/lrleon/Aleph-w/issues/225)) ([53125e6](https://github.com/lrleon/Aleph-w/commit/53125e6fd931de35ee0bb5803a708bba6ee96b8f))

## [7.8.2](https://github.com/lrleon/Aleph-w/compare/v7.8.1...v7.8.2) (2026-11-24)


### Bug Fixes

* **array:** Take the array in the move of FixedQueue, which allocated a queue of 1024 items for the queue that it moved from, and leave that one without capacity, as a moved-from FixedStack ([#223](https://github.com/lrleon/Aleph-w/issues/223)) ([fd55078](https://github.com/lrleon/Aleph-w/commit/fd55078b126413d41e692e78b87e85c6355442c7))
* **hash:** Free the bucket of a key whose insertion in a DynSetLinHash or a DynMapLinHash throws for want of memory, and swap two linear hash tables without building a third array ([#223](https://github.com/lrleon/Aleph-w/issues/223)) ([fd55078](https://github.com/lrleon/Aleph-w/commit/fd55078b126413d41e692e78b87e85c6355442c7))
* **hash:** Take the lists of the other table in the move of DynSetLhash, DynSetHash and DynMapHash, which allocated for it the lists of a table of its capacity in a constructor that is noexcept, and let a table without lists take keys again ([#223](https://github.com/lrleon/Aleph-w/issues/223)) ([fd55078](https://github.com/lrleon/Aleph-w/commit/fd55078b126413d41e692e78b87e85c6355442c7))
* **heap:** Let the constructors of BinHeap, BinHeapVtl and DynBinHeap throw what the default construction of the key of their header node throws ([#223](https://github.com/lrleon/Aleph-w/issues/223)) ([fd55078](https://github.com/lrleon/Aleph-w/commit/fd55078b126413d41e692e78b87e85c6355442c7))
* **list:** Take the header node of the other list in the move of a DynDlist of items whose default construction may throw, instead of building one in a constructor that was noexcept ([#223](https://github.com/lrleon/Aleph-w/issues/223)) ([fd55078](https://github.com/lrleon/Aleph-w/commit/fd55078b126413d41e692e78b87e85c6355442c7))
* **matrix:** Let the default constructor, the moves and swap() of DynMatrix throw what the default construction of its default value throws, with the matrices as they were ([#223](https://github.com/lrleon/Aleph-w/issues/223)) ([fd55078](https://github.com/lrleon/Aleph-w/commit/fd55078b126413d41e692e78b87e85c6355442c7))
* **tree:** Let the move of DynSetTree, DynMapTree and AHMapping throw what the default construction of the key of the header nodes of its empty tree throws, instead of ending the program in a constructor that was noexcept; it stays noexcept when that construction cannot throw ([#223](https://github.com/lrleon/Aleph-w/issues/223)) ([fd55078](https://github.com/lrleon/Aleph-w/commit/fd55078b126413d41e692e78b87e85c6355442c7))


### Performance Improvements

* **hash:** Hash the pairs of MapODhash, MapOLhash, HashMap, DynMapHash and DynMapLinHash through a function object that holds the pointer to the hash function of the keys, instead of a std::bind that each copy and each move of the map allocated ([#223](https://github.com/lrleon/Aleph-w/issues/223)) ([fd55078](https://github.com/lrleon/Aleph-w/commit/fd55078b126413d41e692e78b87e85c6355442c7))

## [7.8.1](https://github.com/lrleon/Aleph-w/compare/v7.8.0...v7.8.1) (2026-11-23)


### Bug Fixes

* **array:** Compute the capacity of FixedQueue with std::bit_ceil(), instead of a shift that was undefined for 0 and past 2^63 and gave FixedQueue(2^63 + 1) a capacity of 1 ([#221](https://github.com/lrleon/Aleph-w/issues/221)) ([911b3f8](https://github.com/lrleon/Aleph-w/commit/911b3f8d84c76de043254eb50c3586a2e2caa14d))
* **array:** Refuse in MemArray, ArrayHeap, FixedQueue and FixedStack a capacity whose bytes do not fit in a size_t before new[], for which GCC with items that have a destructor, and Clang with any, asked the allocator for SIZE_MAX bytes ([#221](https://github.com/lrleon/Aleph-w/issues/221)) ([911b3f8](https://github.com/lrleon/Aleph-w/commit/911b3f8d84c76de043254eb50c3586a2e2caa14d))
* **bitarray:** Compute the bytes of BitArray::set_size() without the sum that wrapped for the last seven sizes of size_t and lost the bits of the array, and refuse a size whose bytes a DynArray cannot hold ([#221](https://github.com/lrleon/Aleph-w/issues/221)) ([911b3f8](https://github.com/lrleon/Aleph-w/commit/911b3f8d84c76de043254eb50c3586a2e2caa14d))
* **dynarray:** Refuse an index past Max_Dim_Allowed in touch(), operator[], reserve() and adjust() of DynArray, as its constructor does, instead of taking it or beginning to allocate every block up to it ([#221](https://github.com/lrleon/Aleph-w/issues/221)) ([911b3f8](https://github.com/lrleon/Aleph-w/commit/911b3f8d84c76de043254eb50c3586a2e2caa14d))
* **heap:** Refuse an ArrayHeap whose array of d + 1 entries does not fit in a size_t, which wrapped to none for SIZE_MAX, so that the first insertion wrote past it ([#221](https://github.com/lrleon/Aleph-w/issues/221)) ([911b3f8](https://github.com/lrleon/Aleph-w/commit/911b3f8d84c76de043254eb50c3586a2e2caa14d))


### Performance Improvements

* **maps:** Take the pairs by reference in keys() and values() of DynMapTree, DynMapHashTable and MapOpenHash, which copied the key and the value of each pair before copying the one that they return ([#220](https://github.com/lrleon/Aleph-w/issues/220)) ([99ff02c](https://github.com/lrleon/Aleph-w/commit/99ff02ce0f313d35d93678ebd0672faf61a8f202))
* **random:** Copy each item once in the copy constructor and the assignment of Random_Set, which took it by value before appending it ([#220](https://github.com/lrleon/Aleph-w/issues/220)) ([99ff02c](https://github.com/lrleon/Aleph-w/commit/99ff02ce0f313d35d93678ebd0672faf61a8f202))
* **sort:** Copy each item of the list once in ranks() and pair_ranks(), which took it by value and, in pair_ranks(), copied it again to its pair ([#220](https://github.com/lrleon/Aleph-w/issues/220)) ([99ff02c](https://github.com/lrleon/Aleph-w/commit/99ff02ce0f313d35d93678ebd0672faf61a8f202))

## [7.8.0](https://github.com/lrleon/Aleph-w/compare/v7.7.5...v7.8.0) (2026-11-22)


### Features

* **huffman:** Add Adaptive_Huffman.H, a one-pass adaptive Huffman codec of bytes (FGK) whose encoder and decoder take their input in chunks ([#213](https://github.com/lrleon/Aleph-w/issues/213)) ([cab9f92](https://github.com/lrleon/Aleph-w/commit/cab9f92d643bb42e2ad6050424730680febc54be))


### Bug Fixes

* **bitarray:** Move a BitArray without the allocation of an empty one, which ended the program when memory ran out ([#217](https://github.com/lrleon/Aleph-w/issues/217)) ([9885d0b](https://github.com/lrleon/Aleph-w/commit/9885d0b9a50c21e42d419926036605e3919c9815))
* **heap:** Keep the elements and the minimum of Fibonacci_Heap and ArcFibonacciHeap when the comparison throws in extract_min(), delete_node(), decrease_key() or update_key(), which keeps its node when the key increases ([#219](https://github.com/lrleon/Aleph-w/issues/219)) ([07acbba](https://github.com/lrleon/Aleph-w/commit/07acbba3868aef912cf45d446254042b80ce42b7))
* **heap:** Leave ArrayHeap as it was when the copy of an item throws in insert(), which counted the item before copying it, and make getMin() move its items instead of copying them ([#219](https://github.com/lrleon/Aleph-w/issues/219)) ([07acbba](https://github.com/lrleon/Aleph-w/commit/07acbba3868aef912cf45d446254042b80ce42b7))
* **heap:** Leave ArrayHeap, BinHeap, DynBinHeap and ArcHeap as they were when the comparison throws in an insertion, an extraction, a removal or an update, instead of counting or linking an item out of order or losing the one taken out ([#219](https://github.com/lrleon/Aleph-w/issues/219)) ([07acbba](https://github.com/lrleon/Aleph-w/commit/07acbba3868aef912cf45d446254042b80ce42b7))
* **heap:** Make heapsort() and faster_heapsort() return before they move their pointer when there is nothing to sort, since an offset applied to a null pointer is undefined ([#219](https://github.com/lrleon/Aleph-w/issues/219)) ([07acbba](https://github.com/lrleon/Aleph-w/commit/07acbba3868aef912cf45d446254042b80ce42b7))
* **heap:** Make verify_heap() of the node heap look at every node, instead of going down by the right children only ([#219](https://github.com/lrleon/Aleph-w/issues/219)) ([07acbba](https://github.com/lrleon/Aleph-w/commit/07acbba3868aef912cf45d446254042b80ce42b7))
* **huffman:** Leave a Huffman encoder with its symbols when the generation of its tree runs out of memory, instead of losing the nodes that were out of the heap ([#217](https://github.com/lrleon/Aleph-w/issues/217)) ([9885d0b](https://github.com/lrleon/Aleph-w/commit/9885d0b9a50c21e42d419926036605e3919c9815))
* **trees:** Keep an interval tree as it was when its comparison, or a copy of an endpoint, throws in an insertion or a removal, instead of keeping a freed node, leaving nodes that hang twice or losing the node taken out ([#217](https://github.com/lrleon/Aleph-w/issues/217)) ([9885d0b](https://github.com/lrleon/Aleph-w/commit/9885d0b9a50c21e42d419926036605e3919c9815))
* **trees:** Make search() of DynIntervalTree noexcept only when its comparison does not throw, and remove the prev() of its iterator, which did not compile ([#217](https://github.com/lrleon/Aleph-w/issues/217)) ([9885d0b](https://github.com/lrleon/Aleph-w/commit/9885d0b9a50c21e42d419926036605e3919c9815))

## [7.7.5](https://github.com/lrleon/Aleph-w/compare/v7.7.4...v7.7.5) (2026-11-21)


### Bug Fixes

* **array:** Give a DynArray a new block once it is filled with the default value, instead of losing it or keeping it half filled when a copy of that value throws ([#215](https://github.com/lrleon/Aleph-w/issues/215)) ([ead9c71](https://github.com/lrleon/Aleph-w/commit/ead9c7186594f66bb1a6e967563a24a1f2789558))
* **heap:** Bound the iterator of a DynArrayHeap by its items instead of its array, which showed the entries that reserve() made as items ([#215](https://github.com/lrleon/Aleph-w/issues/215)) ([ead9c71](https://github.com/lrleon/Aleph-w/commit/ead9c7186594f66bb1a6e967563a24a1f2789558))
* **heap:** Keep a DynArrayHeap as it was when its comparison throws in an insertion or an extraction, or an insertion runs out of memory, instead of leaving it out of order, losing its minimum or counting an item that it did not have ([#215](https://github.com/lrleon/Aleph-w/issues/215)) ([ead9c71](https://github.com/lrleon/Aleph-w/commit/ead9c7186594f66bb1a6e967563a24a1f2789558))

## [7.7.4](https://github.com/lrleon/Aleph-w/compare/v7.7.3...v7.7.4) (2026-11-20)


### Bug Fixes

* **concurrency:** Value-initialize the value of a Synchronized or RwSynchronized built by default, which was indeterminate for a scalar ([#210](https://github.com/lrleon/Aleph-w/issues/210)) ([bdf3325](https://github.com/lrleon/Aleph-w/commit/bdf3325144932f3e8e4c2d9b64002443c6e38ed6))
* **huffman:** Keep the encoder whole when memory runs out for a new symbol, instead of leaving a freed leaf in its heap and freeing it twice ([#212](https://github.com/lrleon/Aleph-w/issues/212)) ([6c5f6fc](https://github.com/lrleon/Aleph-w/commit/6c5f6fc815277cefbbcae7dbd860968dd7ec147b))
* **trees, hash, heap:** Let the code of the user throw from the constructions, moves and swaps of the trees, the buckets of the open hash tables and the sifts of DynArrayHeap, instead of ending the program ([#210](https://github.com/lrleon/Aleph-w/issues/210)) ([bdf3325](https://github.com/lrleon/Aleph-w/commit/bdf3325144932f3e8e4c2d9b64002443c6e38ed6))

## [7.7.3](https://github.com/lrleon/Aleph-w/compare/v7.7.2...v7.7.3) (2026-11-19)


### Bug Fixes

* **bitarray:** Reject a header of BitArray::load() whose count of bytes wraps around, and reserve each byte when it is read ([#207](https://github.com/lrleon/Aleph-w/issues/207)) ([cc8090e](https://github.com/lrleon/Aleph-w/commit/cc8090e11d9be3f8eac047a7a23ba12edfe94408))
* **list, tree:** Make T() the item of a Dnode or Tree_Node built by default, which was indeterminate for the scalars ([#207](https://github.com/lrleon/Aleph-w/issues/207)) ([cc8090e](https://github.com/lrleon/Aleph-w/commit/cc8090e11d9be3f8eac047a7a23ba12edfe94408))


### Performance Improvements

* **maps:** Search DynMapTree by the key with two comparisons per level ([#206](https://github.com/lrleon/Aleph-w/issues/206)) ([55b3542](https://github.com/lrleon/Aleph-w/commit/55b3542d509270a4cd29e1a73d6320e5b2f91d13))

## [7.7.2](https://github.com/lrleon/Aleph-w/compare/v7.7.1...v7.7.2) (2026-11-19)


### Bug Fixes

* **ca:** Disable the copies of Hashlife_Engine and Tile_Cache, which were wrong ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **ca:** Keep Stationary_Detector from removing from an empty buffer with a window of SIZE_MAX ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **ca:** Leave moved-from engines, lattices and observers empty and usable ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **ca:** Let Stationary_Detector throw std::bad_alloc with its buffers in step instead of ending the program ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **concurrency:** Leave a moved-from lock guard without the value ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **csv:** Leave a moved-from CsvReader reading nothing ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **dynarray:** Keep DynArray::swap() and DynArrayHeap coherent when the swap of the default value throws ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **fenwick:** Leave a moved-from Fenwick tree empty and usable ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **fft:** Leave moved-from FFT and NTT plans, convolvers and filters empty ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **filters:** Leave a moved-from cuckoo or quotient filter empty and usable ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **geometry:** Leave a moved-from RangeTree2D or AABBTree empty ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **graph:** Leave moved-from graph and tree algorithms empty and usable ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **hash:** Keep a chained hash table and its keys whole when an allocation fails as it grows or places its keys again ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **hash:** Keep the linear hash tables from ending the program when a copy of a key throws as they grow or shrink ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **hash:** Place the keys of a chained or open hash table again in set_hash_fct(), and refuse a linear table that has keys ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **lists:** Keep del_ne() of the iterators of Dlink and DynList from throwing inside noexcept ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **maps:** Find the pairs of DynMapHash and DynMapLinHash after set_hash_fct(), which also takes a hash function of the keys ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **maps:** Let the searches of MapOLhash and MapODhash throw what the copy of the key throws instead of ending the program ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **maps:** Search DynMapTree by the key, without building a pair, so that a search does not allocate ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **nodes:** Let the copies and moves of the keys of the nodes and of Dnode throw instead of ending the program ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **rand-tree:** Throw std::out_of_range from split_pos() past the end instead of ending the program ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **search:** Leave a moved-from solution collector empty ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **simplex:** Reject put_restriction() once the tableau exists, and print the ranges of the errors without wrapping ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **skiplist:** Lower the level of SkipList::remove() and keep it from reading past its top ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **strings:** Leave a moved-from Aho_Corasick or suffix structure empty ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **structures:** Leave moved-from trees, tables, heaps and skip lists empty ([#201](https://github.com/lrleon/Aleph-w/issues/201)) ([cad51e5](https://github.com/lrleon/Aleph-w/commit/cad51e5ce6001c56211deafa914ee8ed872e2b76))
* **trees:** End the iterators of the ranked trees at a position that an int cannot hold, instead of wrapping around ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **trees:** End the iterators of the ranked trees past the end instead of throwing, and let that of Avl_Tree_Rk and Rb_Tree_Rk compile ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **trees:** Free and uncount the node that a removal of DynSetTree or DynMapTree takes out when copying what it returns throws ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **trees:** Let the comparison of the trees throw through their operations instead of ending the program ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))
* **zip:** Let get_curr_ne() of the zip iterators throw what the copy of an item throws ([#204](https://github.com/lrleon/Aleph-w/issues/204)) ([65571f4](https://github.com/lrleon/Aleph-w/commit/65571f4f12022db919074ef8964c34db8d0d9999))

## [7.7.1](https://github.com/lrleon/Aleph-w/compare/v7.7.0...v7.7.1) (2026-11-17)


### Bug Fixes

* **bplus:** Keep the tree whole when an insertion runs out of memory ([#200](https://github.com/lrleon/Aleph-w/issues/200)) ([d136024](https://github.com/lrleon/Aleph-w/commit/d136024f5e65ab81e61c8ae1055c86329e7fed68))
* **csv:** Keep the bytes of a short stream in csv_skip_bom() ([#199](https://github.com/lrleon/Aleph-w/issues/199)) ([18e76c8](https://github.com/lrleon/Aleph-w/commit/18e76c8d9cad565bd6500d7a7383faeb659736f9))
* **fft:** Find every zero of a polynomial whose balancing shrinks a term ([#200](https://github.com/lrleon/Aleph-w/issues/200)) ([d136024](https://github.com/lrleon/Aleph-w/commit/d136024f5e65ab81e61c8ae1055c86329e7fed68))
* **graph:** Do not compile _In_Iterator on a digraph type ([#193](https://github.com/lrleon/Aleph-w/issues/193)) ([ad21976](https://github.com/lrleon/Aleph-w/commit/ad219768331a894e7b90325568e56285888cd9d2))
* **link-cut:** Export a tree whose vertices come before their parents ([#199](https://github.com/lrleon/Aleph-w/issues/199)) ([18e76c8](https://github.com/lrleon/Aleph-w/commit/18e76c8d9cad565bd6500d7a7383faeb659736f9))
* **list:** Free the items of a DynList or DynSkipList whose build throws ([#194](https://github.com/lrleon/Aleph-w/issues/194)) ([c207d54](https://github.com/lrleon/Aleph-w/commit/c207d548cef65b914db39e61ce77018f91c9fae4))
* **net:** Validate the lines of a DIMACS file when importing a network ([#199](https://github.com/lrleon/Aleph-w/issues/199)) ([18e76c8](https://github.com/lrleon/Aleph-w/commit/18e76c8d9cad565bd6500d7a7383faeb659736f9))
* **polynomial:** Do not hang when a floating division overflows ([#199](https://github.com/lrleon/Aleph-w/issues/199)) ([18e76c8](https://github.com/lrleon/Aleph-w/commit/18e76c8d9cad565bd6500d7a7383faeb659736f9))
* **sort:** Let a throwing comparison through the heapsorts ([#200](https://github.com/lrleon/Aleph-w/issues/200)) ([d136024](https://github.com/lrleon/Aleph-w/commit/d136024f5e65ab81e61c8ae1055c86329e7fed68))
* **streaming:** Leave a moved-from sketch empty and usable ([#200](https://github.com/lrleon/Aleph-w/issues/200)) ([d136024](https://github.com/lrleon/Aleph-w/commit/d136024f5e65ab81e61c8ae1055c86329e7fed68))
* **zip:** Call the operation of the zip functions as an lvalue ([#199](https://github.com/lrleon/Aleph-w/issues/199)) ([18e76c8](https://github.com/lrleon/Aleph-w/commit/18e76c8d9cad565bd6500d7a7383faeb659736f9))


### Performance Improvements

* **array:** Copy and grow a MemArray of trivial items with memcpy() ([#195](https://github.com/lrleon/Aleph-w/issues/195)) ([52d4553](https://github.com/lrleon/Aleph-w/commit/52d45534e94e012a47ea4cc1e668e939ea418b85))

## [7.7.0](https://github.com/lrleon/Aleph-w/compare/v7.6.2...v7.7.0) (2026-11-15)


### Features

* **graph:** Add Bounded_Cycle_Index, the short cycles through each arc ([04786c9](https://github.com/lrleon/Aleph-w/commit/04786c9634e8f1ec4353ba70a636e703d283ace2))

## [7.6.2](https://github.com/lrleon/Aleph-w/compare/v7.6.1...v7.6.2) (2026-11-13)


### Performance Improvements

* **errors:** Keep the stream of an error message out of the frame ([#188](https://github.com/lrleon/Aleph-w/issues/188)) ([5b44752](https://github.com/lrleon/Aleph-w/commit/5b4475212d3ba6027a595419c417dcf2677963ff))

## [7.6.1](https://github.com/lrleon/Aleph-w/compare/v7.6.0...v7.6.1) (2026-11-12)


### Bug Fixes

* **examples:** Read the time of each sort before checking its result ([#187](https://github.com/lrleon/Aleph-w/issues/187)) ([63b36f9](https://github.com/lrleon/Aleph-w/commit/63b36f96741dbfd883fafc0a903350aaace81ea8))

### Performance Improvements

* **flow:** Use unchecked accessors and Aleph containers in the flows ([#182](https://github.com/lrleon/Aleph-w/issues/182)) ([53b4580](https://github.com/lrleon/Aleph-w/commit/53b458001d7d158b6631137bceb902c3890f2781))
* **sort:** Sort with pattern-defeating quicksort in introsort() ([#186](https://github.com/lrleon/Aleph-w/issues/186)) ([80cb659](https://github.com/lrleon/Aleph-w/commit/80cb659073ee88781f95e6f2156c8beb03b28a52))
* **sort:** Take the median of three in the sorts of a DynArray ([#187](https://github.com/lrleon/Aleph-w/issues/187)) ([63b36f9](https://github.com/lrleon/Aleph-w/commit/63b36f96741dbfd883fafc0a903350aaace81ea8))

## [7.6.0](https://github.com/lrleon/Aleph-w/compare/v7.5.0...v7.6.0) (2026-11-11)


### Bug Fixes

* **flow:** Make the floating flows end and reach their optimum ([#173](https://github.com/lrleon/Aleph-w/issues/173)) ([b5e8522](https://github.com/lrleon/Aleph-w/commit/b5e8522de7489e0e149a4054fbce8797288579ad))
* **flow:** Support infinite capacities in every flow algorithm ([#179](https://github.com/lrleon/Aleph-w/issues/179)) ([3996f1e](https://github.com/lrleon/Aleph-w/commit/3996f1e8a5979e80cdad8994951be2e5a30b26ae))


### Deprecated

* `float` as the type of a flow: `Net_Arc` warns when it is instantiated with it, as its precision is below what the tolerances of the floating flows need; use `double`. Rejected in 8.0.0; see `docs/release-notes/7.6.0.md`.
* `Network_Simplex::set_lower_bound()`, `get_lower_bound()` and `residual_lower()`: `Network_Simplex` supports no lower bound but 0; use the flow of the arc instead of `residual_lower()`. Removal in 8.0.0.

## [7.5.0](https://github.com/lrleon/Aleph-w/compare/v7.4.0...v7.5.0) (2026-11-08)


### Features

* Harden al-*.H, K2Tree, the thread pools, IO_Graph, Eppstein and Johnson ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **numeric:** Constrain the keys and the numbers of al-*.H by concepts ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))


### Bug Fixes

* **geometry:** Extend the snapshot of KDTreePointSearch to its points ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **graph:** Keep the queries of Johnson when a potential is below lowest() ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **graph:** Leave out of the index of Eppstein the nodes beyond max() ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **io_graph:** Check the loaded streams, and undo a failed load ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **k2tree:** Extend the region to the points inserted outside it ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **numeric:** Fix the domains, the vectors and the matrices of al-*.H ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **threads:** Fix WorkersSet and QueueTheadsPool, and deprecate them ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **threads:** Let an event shut its QueueTheadsPool down ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))
* **threads:** Shut down the pools also while they wait ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))


### Performance Improvements

* **geometry:** Compute VoronoiDiagramFortune as VoronoiDiagram does ([#171](https://github.com/lrleon/Aleph-w/issues/171)) ([395efc4](https://github.com/lrleon/Aleph-w/commit/395efc4a3e355706892236c4815bebaf5e6d8a2e))


### Deprecated

* `VoronoiDiagramFortune`: use `VoronoiDiagram`, which it calls now, and which gives the same diagram. Removal in 8.0.0; see `docs/release-notes/7.5.0.md`.
* `WorkersSet` (`worker_pool.H`), `QueueTheadsPool` and the global `ConsumerQueueEvent` (`q-consumer-threads.H`), which nothing of Aleph uses: use `ThreadPool` (`thread_pool.H`). Removal in 8.0.0.

## [7.4.0](https://github.com/lrleon/Aleph-w/compare/v7.3.6...v7.4.0) (2026-11-06)


### Features

* **build:** Make GSL optional with ALEPH_WITH_GSL ([#169](https://github.com/lrleon/Aleph-w/issues/169)) ([e6c6b4d](https://github.com/lrleon/Aleph-w/commit/e6c6b4d5e8eac4bdb8b584a0d877c68e28fe448f))
* **random:** Replace GSL in the random generators ([#166](https://github.com/lrleon/Aleph-w/issues/166)) ([0a4884d](https://github.com/lrleon/Aleph-w/commit/0a4884d46f0b2da1f4c47ff23ff44a222ad2d395))
* **random:** Replace GSL in the randomized structures ([#164](https://github.com/lrleon/Aleph-w/issues/164)) ([700e98a](https://github.com/lrleon/Aleph-w/commit/700e98a829d2d0b5f84e2a2188d58615ee11b73e))


### Bug Fixes

* **lfit:** Take the errors from the residuals, and fit without GSL ([#167](https://github.com/lrleon/Aleph-w/issues/167)) ([d899edd](https://github.com/lrleon/Aleph-w/commit/d899edd2600bc49ed7d353eba9259c9689db337f))
* **random:** Clear rand_gen when gen_random_euclidian_graph() throws ([#166](https://github.com/lrleon/Aleph-w/issues/166)) ([0a4884d](https://github.com/lrleon/Aleph-w/commit/0a4884d46f0b2da1f4c47ff23ff44a222ad2d395))
* **random:** Make RandTree not copyable, since a copy freed its generator twice ([#166](https://github.com/lrleon/Aleph-w/issues/166)) ([0a4884d](https://github.com/lrleon/Aleph-w/commit/0a4884d46f0b2da1f4c47ff23ff44a222ad2d395))
* **random:** Throw on the element of Reservoir_Sampler after 2^32 - 1 ones, which made GSL end the program ([#166](https://github.com/lrleon/Aleph-w/issues/166)) ([0a4884d](https://github.com/lrleon/Aleph-w/commit/0a4884d46f0b2da1f4c47ff23ff44a222ad2d395))
* **treap:** Take the nodes and the generator in a move of Treap and Treap_Rk, which kept the head of the moved one ([#164](https://github.com/lrleon/Aleph-w/issues/164)) ([700e98a](https://github.com/lrleon/Aleph-w/commit/700e98a829d2d0b5f84e2a2188d58615ee11b73e))


### Deprecated

* `gsl_rng_object()` of `Treap`, `Rand_Tree`, `SkipList`, `DynSkipList` and `Interval_Tree`, and `Random_Set::get_rng()`: use `rng()`, which gives their `Gsl_Compatible_Rng`. They exist only while `ALEPH_WITH_GSL` is 1. Removal in 8.0.0; see `docs/release-notes/7.4.0.md`.
* `ran_array.h` (`ran_start()`, `ran_arr_next()`, `ran_arr_ptr` and `ran_arr_cycle()`), Knuth's generator, which nothing of Aleph uses: use the engines of `<random>`. Removal in 8.0.0, with `ran_array.c`.
* `aleph-exceptions.H` (`AlephException`, its exceptions, `DEFINE_ALEPH_EXCEPTION` and `ALEPHTHROW`): use the macros of `ah-errors.H`. Removal in 8.0.0; `LFit`, which throws `SizeMismatch` until then, throws `std::invalid_argument` from 8.0.0.

## [7.3.6](https://github.com/lrleon/Aleph-w/compare/v7.3.5...v7.3.6) (2026-11-04)


### Bug Fixes

* **simplex:** Give RevisedSimplex a first phase, and refactorize its inverse of the basis ([#162](https://github.com/lrleon/Aleph-w/issues/162)) ([4acb0b3](https://github.com/lrleon/Aleph-w/commit/4acb0b375cfbd8d3358c3a4b8adeecefa1bd07b9))
* **simplex:** Keep Dantzig's rule from cycling on degenerate programs ([#162](https://github.com/lrleon/Aleph-w/issues/162)) ([4acb0b3](https://github.com/lrleon/Aleph-w/commit/4acb0b375cfbd8d3358c3a4b8adeecefa1bd07b9))
* **simplex:** Make print_matrix(), latex_matrix() and latex_solve() compile ([#162](https://github.com/lrleon/Aleph-w/issues/162)) ([4acb0b3](https://github.com/lrleon/Aleph-w/commit/4acb0b375cfbd8d3358c3a4b8adeecefa1bd07b9))
* **simplex:** Read the solution from the basic variable of each row ([#162](https://github.com/lrleon/Aleph-w/issues/162)) ([4acb0b3](https://github.com/lrleon/Aleph-w/commit/4acb0b375cfbd8d3358c3a4b8adeecefa1bd07b9))
* **simplex:** Scale the program before solving it ([#162](https://github.com/lrleon/Aleph-w/issues/162)) ([4acb0b3](https://github.com/lrleon/Aleph-w/commit/4acb0b375cfbd8d3358c3a4b8adeecefa1bd07b9))
* **simplex:** Solve in two phases, and fix the sensitivity analysis ([#162](https://github.com/lrleon/Aleph-w/issues/162)) ([4acb0b3](https://github.com/lrleon/Aleph-w/commit/4acb0b375cfbd8d3358c3a4b8adeecefa1bd07b9))
* **simplex:** Take the constraints with a negative right-hand side as written ([#162](https://github.com/lrleon/Aleph-w/issues/162)) ([4acb0b3](https://github.com/lrleon/Aleph-w/commit/4acb0b375cfbd8d3358c3a4b8adeecefa1bd07b9))

## [7.3.5](https://github.com/lrleon/Aleph-w/compare/v7.3.4...v7.3.5) (2026-11-04)


### Bug Fixes

* **list:** Keep the item that DynList::Iterator::del() removes when its move throws ([#161](https://github.com/lrleon/Aleph-w/issues/161)) ([836cb1a](https://github.com/lrleon/Aleph-w/commit/836cb1abe42ebdf52f94155bc9d9f6c8703a4ecb))
* **list:** Lower the size of DynListStack and DynListQueue on a delete through their iterators ([#161](https://github.com/lrleon/Aleph-w/issues/161)) ([836cb1a](https://github.com/lrleon/Aleph-w/commit/836cb1abe42ebdf52f94155bc9d9f6c8703a4ecb))

### Performance Improvements

* **list:** Keep the count of the items of DynList ([#161](https://github.com/lrleon/Aleph-w/issues/161)) ([836cb1a](https://github.com/lrleon/Aleph-w/commit/836cb1abe42ebdf52f94155bc9d9f6c8703a4ecb))
* **list:** Split the doubly linked lists without moving their nodes ([#159](https://github.com/lrleon/Aleph-w/issues/159)) ([6eb7416](https://github.com/lrleon/Aleph-w/commit/6eb7416b600138cc3e2da160c5c95e795034a179))

## [7.3.4](https://github.com/lrleon/Aleph-w/compare/v7.3.3...v7.3.4) (2026-11-03)


### Bug Fixes

* Address the small items of the 7.3.3 backlog ([#157](https://github.com/lrleon/Aleph-w/issues/157)) ([4905326](https://github.com/lrleon/Aleph-w/commit/49053265314130f12e046e45c770e1bc4408cfa9))
* **list:** Keep the first item of DynList, DynListStack and DynListQueue when its move throws ([#157](https://github.com/lrleon/Aleph-w/issues/157)) ([4905326](https://github.com/lrleon/Aleph-w/commit/49053265314130f12e046e45c770e1bc4408cfa9))
* **graph:** Make Unconnected_Components and inconnected_components() throw on a digraph ([#157](https://github.com/lrleon/Aleph-w/issues/157)) ([4905326](https://github.com/lrleon/Aleph-w/commit/49053265314130f12e046e45c770e1bc4408cfa9))
* **graph:** Make map_in_arcs and map_out_arcs take an actual std::function with T given ([#157](https://github.com/lrleon/Aleph-w/issues/157)) ([4905326](https://github.com/lrleon/Aleph-w/commit/49053265314130f12e046e45c770e1bc4408cfa9))
* **flow:** Give the random preflow a seed, and make a floating flow fail to compile under -ffast-math ([#157](https://github.com/lrleon/Aleph-w/issues/157)) ([4905326](https://github.com/lrleon/Aleph-w/commit/49053265314130f12e046e45c770e1bc4408cfa9))
* **tree:** Turn off a warning of GCC 12 and on about free_detached_tree(), where nothing dangles ([#157](https://github.com/lrleon/Aleph-w/issues/157)) ([4905326](https://github.com/lrleon/Aleph-w/commit/49053265314130f12e046e45c770e1bc4408cfa9))
* **test:** Build the tests of the lists without elisions, and share the helpers of the contract matrix ([#157](https://github.com/lrleon/Aleph-w/issues/157)) ([4905326](https://github.com/lrleon/Aleph-w/commit/49053265314130f12e046e45c770e1bc4408cfa9))

## [7.3.3](https://github.com/lrleon/Aleph-w/compare/v7.3.2...v7.3.3) (2026-11-02)


### Bug Fixes

* Address the 7.3.2 review and test the graphs exhaustively ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **errors:** Take the condition of the throwing macros as an if does, and make them a while again ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **graph:** Let what the arc filters throw reach the caller of every algorithm ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **graph:** Make the shortest paths, Johnson and the k shortest paths work near the limits of the type ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **graph:** Give the arcs into a node of a digraph, with In_Arcs_Index and the forms that take the graph ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **graph:** Take the filter object where only its type could be given ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **graph:** Make the walks of Eppstein go on from the target ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **flow:** Give the maximum flow with floating capacities, and with an arc from the source to the sink ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **matching:** Make the Hungarian assignment right near the limits, and the bipartite matching maximum on graphs that are not directed ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **list:** Keep the items of the sorts of lists and of DynDlist when a comparison or a move throws ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **heap:** Keep the Fibonacci heaps whole when the move of their comparison throws ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **test:** Test the graph algorithms exhaustively, and their filters by a contract matrix ([#155](https://github.com/lrleon/Aleph-w/issues/155)) ([951e9a0](https://github.com/lrleon/Aleph-w/commit/951e9a0cf0816bd6879b61915ad3e1065f8c5e43))
* **graph:** Make latex_floyd.H take the lightest of the parallel arcs ([#153](https://github.com/lrleon/Aleph-w/issues/153)) ([5b4d233](https://github.com/lrleon/Aleph-w/commit/5b4d233c5c283e6d6f074a8b7920bf6dfd4937aa))

## [7.3.2](https://github.com/lrleon/Aleph-w/compare/v7.3.1...v7.3.2) (2026-10-29)


### Bug Fixes

* Address the 7.2.2 and 7.3.1 reviews and the graph audit ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **errors:** Make the throwing macros a loop that runs once, and reject a message that gives void ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **graph:** Make the depth-first searches iterative ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **graph:** Give every planar graph its LR embedding ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **graph:** Make the copies of the graph algorithms map back to the graph ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **graph:** Let the random generators build one graph after another ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **heap:** Keep the Fibonacci heaps whole when the comparison throws ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **sort:** Make mergesort() stable ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **tree:** Make the functions of the trees and their writers iterative ([#151](https://github.com/lrleon/Aleph-w/issues/151)) ([7143029](https://github.com/lrleon/Aleph-w/commit/714302931affdd833b0db3d12459691ce547271f))
* **heap:** Let DynBinHeap pass on what the comparison throws ([#149](https://github.com/lrleon/Aleph-w/issues/149)) ([87a2a34](https://github.com/lrleon/Aleph-w/commit/87a2a341cff6881ce8e2fcd4d2fe6e34947473fb))

## [7.3.1](https://github.com/lrleon/Aleph-w/compare/v7.3.0...v7.3.1) (2026-10-26)


### Bug Fixes

* **graph:** Make Floyd-Warshall stop at the first negative cycle ([#147](https://github.com/lrleon/Aleph-w/issues/147)) ([e74203e](https://github.com/lrleon/Aleph-w/commit/e74203e095d035aef1398c061897cf8494f73315))

## [7.3.0](https://github.com/lrleon/Aleph-w/compare/v7.2.2...v7.3.0) (2026-10-26)


### Features

* **graph:** Let Floyd-Warshall and the weight totals take a distance ([#145](https://github.com/lrleon/Aleph-w/issues/145)) ([62c621d](https://github.com/lrleon/Aleph-w/commit/62c621d9238ebe42e62baecd327467da9f13188c))


### Bug Fixes

* **errors:** Make the conditional macros take no else ([#145](https://github.com/lrleon/Aleph-w/issues/145)) ([62c621d](https://github.com/lrleon/Aleph-w/commit/62c621d9238ebe42e62baecd327467da9f13188c))
* **graph:** Let the weight totals pass on what the distance throws ([#145](https://github.com/lrleon/Aleph-w/issues/145)) ([62c621d](https://github.com/lrleon/Aleph-w/commit/62c621d9238ebe42e62baecd327467da9f13188c))

## [7.2.2](https://github.com/lrleon/Aleph-w/compare/v7.2.1...v7.2.2) (2026-10-26)


### Bug Fixes

* **graph:** Make Kruskal accept a distance held in a variable ([#144](https://github.com/lrleon/Aleph-w/issues/144)) ([34ce543](https://github.com/lrleon/Aleph-w/commit/34ce5438d12c574075fa5b35432bb466c9a41667))
* **heap:** Empty the Fibonacci heaps without overflowing the stack ([#143](https://github.com/lrleon/Aleph-w/issues/143)) ([7fcb07e](https://github.com/lrleon/Aleph-w/commit/7fcb07ead53384fa6aed66a3016f4c35940161e6))
* **heap:** Keep the heaps valid across swap, moves and clear() ([#141](https://github.com/lrleon/Aleph-w/issues/141)) ([2131b3d](https://github.com/lrleon/Aleph-w/commit/2131b3d5819daca228091b6d575ffa4c6c09b8b0))
* **graph:** Make a copy of Kruskal keep its own distance ([#144](https://github.com/lrleon/Aleph-w/issues/144)) ([34ce543](https://github.com/lrleon/Aleph-w/commit/34ce5438d12c574075fa5b35432bb466c9a41667))

## [7.2.1](https://github.com/lrleon/Aleph-w/compare/v7.2.0...v7.2.1) (2026-10-24)


### Bug Fixes

* **graph:** Make Floyd-Warshall handle parallel arcs and loops ([#139](https://github.com/lrleon/Aleph-w/issues/139)) ([2c4ccb5](https://github.com/lrleon/Aleph-w/commit/2c4ccb543db909025d6d74e250aa44a2e185c8dd))
* **graph:** Make Prim map its tree back and free its data on failure ([#140](https://github.com/lrleon/Aleph-w/issues/140)) ([aadcb40](https://github.com/lrleon/Aleph-w/commit/aadcb4032a3cf51ac259b9d07108e6d6964559ee))
* **graph:** Make Prim order arcs by its distance and paint its tree ([#137](https://github.com/lrleon/Aleph-w/issues/137)) ([c2960a4](https://github.com/lrleon/Aleph-w/commit/c2960a431a0cee797516e657bbca76d06383dfe6))
* **heap:** Let what the comparison throws reach the caller of the binary heap ([#137](https://github.com/lrleon/Aleph-w/issues/137)) ([c2960a4](https://github.com/lrleon/Aleph-w/commit/c2960a431a0cee797516e657bbca76d06383dfe6))
* **graph:** Make Floyd-Warshall throw when a distance underflows ([#139](https://github.com/lrleon/Aleph-w/issues/139)) ([2c4ccb5](https://github.com/lrleon/Aleph-w/commit/2c4ccb543db909025d6d74e250aa44a2e185c8dd))

## [7.2.0](https://github.com/lrleon/Aleph-w/compare/v7.1.2...v7.2.0) (2026-10-22)


### Features

* **geom:** Enable the point.H formatters with libc++ 17 and 18 ([#129](https://github.com/lrleon/Aleph-w/issues/129)) ([2dd008e](https://github.com/lrleon/Aleph-w/commit/2dd008eafcba1c6ea2ba49da8dc8b10c3cea556e))
* **graphs:** Rewrite generate_df_tree.H to draw df and low trees ([#127](https://github.com/lrleon/Aleph-w/issues/127)) ([2f5436f](https://github.com/lrleon/Aleph-w/commit/2f5436fdb73220ea5f1b8bc065c39de802bc46cd))
* **hash:** Add set_with_resize() and shrink tables on remove(key) ([#130](https://github.com/lrleon/Aleph-w/issues/130)) ([0d27b83](https://github.com/lrleon/Aleph-w/commit/0d27b838152201c5fdcf4e85a6cf7a061d0e539b))


### Bug Fixes

* **trees:** Check the depth in generate_tree() before writing past its buffer ([#127](https://github.com/lrleon/Aleph-w/issues/127)) ([2f5436f](https://github.com/lrleon/Aleph-w/commit/2f5436fdb73220ea5f1b8bc065c39de802bc46cd))
* **hash:** Keep the capacity, without throwing or ending the program, when a removal cannot shrink the table for lack of memory ([#130](https://github.com/lrleon/Aleph-w/issues/130)) ([0d27b83](https://github.com/lrleon/Aleph-w/commit/0d27b838152201c5fdcf4e85a6cf7a061d0e539b))
* **hash:** Make DynLhashTable use its comparator, keep its configuration in copies and refuse a key already in the table ([#130](https://github.com/lrleon/Aleph-w/issues/130)) ([0d27b83](https://github.com/lrleon/Aleph-w/commit/0d27b838152201c5fdcf4e85a6cf7a061d0e539b))
* **hash:** Check the pointer given to ODhashTable::remove_ptr() ([#130](https://github.com/lrleon/Aleph-w/issues/130)) ([0d27b83](https://github.com/lrleon/Aleph-w/commit/0d27b838152201c5fdcf4e85a6cf7a061d0e539b))
* **hash:** Keep busy_slots() of the linear hash table equal to its busy lists ([#130](https://github.com/lrleon/Aleph-w/issues/130)) ([0d27b83](https://github.com/lrleon/Aleph-w/commit/0d27b838152201c5fdcf4e85a6cf7a061d0e539b))
* **hash:** Stop the chained tables from rebuilding at the same size or growing back when they shrink ([#130](https://github.com/lrleon/Aleph-w/issues/130)) ([0d27b83](https://github.com/lrleon/Aleph-w/commit/0d27b838152201c5fdcf4e85a6cf7a061d0e539b))

## [7.1.2](https://github.com/lrleon/Aleph-w/compare/v7.1.1...v7.1.2) (2026-10-20)


### Bug Fixes

* **primes:** Stop skipping n + 1 in next_prime_number_greater_than() ([#125](https://github.com/lrleon/Aleph-w/issues/125)) ([0d36f8e](https://github.com/lrleon/Aleph-w/commit/0d36f8e823bcc381c0c50f3d9f807318044280e8))
* **primes:** Stop the int counter of is_prime() from overflowing ([#125](https://github.com/lrleon/Aleph-w/issues/125)) ([0d36f8e](https://github.com/lrleon/Aleph-w/commit/0d36f8e823bcc381c0c50f3d9f807318044280e8))

## [7.1.1](https://github.com/lrleon/Aleph-w/compare/v7.1.0...v7.1.1) (2026-10-19)


### Bug Fixes

* **build:** Ship libalephca_c and make the .deb install on more distros ([#122](https://github.com/lrleon/Aleph-w/issues/122)) ([c7f2856](https://github.com/lrleon/Aleph-w/commit/c7f285642c3ef79463e877de8ce601802ca23ce5))

## [7.1.0](https://github.com/lrleon/Aleph-w/compare/v7.0.1...v7.1.0) (2026-10-18)


### Features

* **concurrency:** Deliver cancellation to condition-variable waiters ([#119](https://github.com/lrleon/Aleph-w/issues/119)) ([11c5c01](https://github.com/lrleon/Aleph-w/commit/11c5c0161235519e5089f64974d209d777e83cfc))


### Bug Fixes

* **hash:** Count removed keys' buckets and stop del() at the last key ([#121](https://github.com/lrleon/Aleph-w/issues/121)) ([d37658b](https://github.com/lrleon/Aleph-w/commit/d37658bf9ad0a64f19717687bee16b4b7c618472))


### Deprecated

* `CancellationToken::notify_on_cancel(std::condition_variable &)` (`thread_pool.H`): use `notify_on_cancel(cv, mutex)`, which cannot miss the notification. Removal no earlier than 8.0.0. Taking the address of `notify_on_cancel` now needs the type of the overload; see `docs/release-notes/7.1.0.md`.

## [7.0.1](https://github.com/lrleon/Aleph-w/compare/v7.0.0...v7.0.1) (2026-10-17)


### Bug Fixes

* **build:** Export C++20 and make the headers compile alone and together ([#117](https://github.com/lrleon/Aleph-w/issues/117)) ([dc63843](https://github.com/lrleon/Aleph-w/commit/dc638433eef186b6401cd86419bf16a2b7a8bf3d))
* **concurrency:** Deliver cancellations safely and recover failed starts ([#116](https://github.com/lrleon/Aleph-w/issues/116)) ([da6a686](https://github.com/lrleon/Aleph-w/commit/da6a6867bb9ef0e35cf4fc4a5a08906453ff5d64))
* **containers:** Keep FlatMap, FlatSet and tree sets valid under aliasing, exceptions and degenerate shapes ([#109](https://github.com/lrleon/Aleph-w/issues/109)) ([259d152](https://github.com/lrleon/Aleph-w/commit/259d15207660b92eef6379376d6b61e397f238c9))
* **docs:** Correct build and versioning docs and brace error macros ([#118](https://github.com/lrleon/Aleph-w/issues/118)) ([b7c9afb](https://github.com/lrleon/Aleph-w/commit/b7c9afb72107c8bb824dd0d11a9806957b8aaa88))
* **graph:** Use the given distance and free cookies in shortest paths ([#113](https://github.com/lrleon/Aleph-w/issues/113)) ([3c011f5](https://github.com/lrleon/Aleph-w/commit/3c011f5fe0f9e2cd7669354bae6bdb122e30a4e6))
* **hash:** Handle failed insertions, full tables and shrinking in open addressing tables ([#112](https://github.com/lrleon/Aleph-w/issues/112)) ([e2b1280](https://github.com/lrleon/Aleph-w/commit/e2b12806a8196e02ab9348c2d7dd444fc747db29))
* **hash:** Keep hash tables consistent through copy, move and swap ([#111](https://github.com/lrleon/Aleph-w/issues/111)) ([c6291a4](https://github.com/lrleon/Aleph-w/commit/c6291a47a40cfa0b1c31d7580a6b7c81e703e747))
* **overflow:** Make pattern readers and engines report integer overflow ([#114](https://github.com/lrleon/Aleph-w/issues/114)) ([f6810cb](https://github.com/lrleon/Aleph-w/commit/f6810cb5dd1c553dfe4abf5a239548ec6ebec312))

## [7.0.0](https://github.com/lrleon/Aleph-w/compare/v6.1.0...v7.0.0) (2026-10-12)


### ⚠ BREAKING CHANGES

* **array:** Overhaul MemArray, Array, and ArrayQueue ([#108](https://github.com/lrleon/Aleph-w/issues/108))

### Features

* **array:** Overhaul MemArray, Array, and ArrayQueue ([#108](https://github.com/lrleon/Aleph-w/issues/108)) ([3503de8](https://github.com/lrleon/Aleph-w/commit/3503de8fb3adbf39aa52adf1c32af6f465381852))
* **fuzz:** Add libFuzzer harnesses for DynArray, sorting, compiler front end and CSV utilities ([#105](https://github.com/lrleon/Aleph-w/issues/105)) ([21e388a](https://github.com/lrleon/Aleph-w/commit/21e388a73a862c1d13788747d2c0f0bbbd808b17))


### Bug Fixes

* **ca:** Bound the live cells read_rle stores ([#107](https://github.com/lrleon/Aleph-w/issues/107)) ([d8f113f](https://github.com/lrleon/Aleph-w/commit/d8f113fd2142896e6399202dde24f918c2f3f5f4))

## [6.1.0](https://github.com/lrleon/Aleph-w/compare/v6.0.0...v6.1.0) (2026-10-04)


### Features

* **core:** Add arbitrage cycle detection ([#103](https://github.com/lrleon/Aleph-w/issues/103)) ([b758d85](https://github.com/lrleon/Aleph-w/commit/b758d8520bb0a4cb8d85724d4c03f864a2236052))

## [6.0.0](https://github.com/lrleon/Aleph-w/compare/v5.11.0...v6.0.0) (2026-09-28)


### ⚠ BREAKING CHANGES

* add TikZ galleries and tighten container APIs ([#98](https://github.com/lrleon/Aleph-w/issues/98))

### Features

* add TikZ galleries and tighten container APIs ([#98](https://github.com/lrleon/Aleph-w/issues/98)) ([97cd79b](https://github.com/lrleon/Aleph-w/commit/97cd79b2bd057c7795715de2c39d115c95c238c9))

## [5.11.0](https://github.com/lrleon/Aleph-w/compare/v5.10.0...v5.11.0) (2026-07-20)


### Features

* **core:** agregar MemorySanitizer, mejorar Regular_Polygon, QuadTre… ([#95](https://github.com/lrleon/Aleph-w/issues/95)) ([334bed0](https://github.com/lrleon/Aleph-w/commit/334bed03f2c0d919cdb63e766798db38107d4b50))

## [5.10.0](https://github.com/lrleon/Aleph-w/compare/v5.9.0...v5.10.0) (2026-07-19)


### Features

* **core:** Implement R-tree and R*-tree data structures ([#93](https://github.com/lrleon/Aleph-w/issues/93)) ([d8389ea](https://github.com/lrleon/Aleph-w/commit/d8389ea2e0c21ce647f856e30fa563f278614f03))

## [5.9.0](https://github.com/lrleon/Aleph-w/compare/v5.8.0...v5.9.0) (2026-07-14)


### Features

* **core:** Add persistent treap and vector containers ([#88](https://github.com/lrleon/Aleph-w/issues/88)) ([f0e3e7f](https://github.com/lrleon/Aleph-w/commit/f0e3e7f724a8802485d01e5ad24b38689ccec070))

## [5.8.0](https://github.com/lrleon/Aleph-w/compare/v5.7.0...v5.8.0) (2026-07-12)


### Features

* **core:** Add Rope data structure implementation ([#87](https://github.com/lrleon/Aleph-w/issues/87)) ([74a40dc](https://github.com/lrleon/Aleph-w/commit/74a40dcdd279be4b4fc165a7e688eb741185903a))
* **core:** Implement Radix and Patricia Tries ([a9246ec](https://github.com/lrleon/Aleph-w/commit/a9246ec5c95f1cc57c978d678a3628be4355e190))
* **core:** Implement Radix and Patricia Tries ([79c00de](https://github.com/lrleon/Aleph-w/commit/79c00de6af4ddb6768379d98bef07708edd95e92))
* **core:** Implement Radix and Patricia Tries ([#85](https://github.com/lrleon/Aleph-w/issues/85)) ([09d58c2](https://github.com/lrleon/Aleph-w/commit/09d58c2b12793b551731d0d9d8e9281a63d554a9))

## [5.7.0](https://github.com/lrleon/Aleph-w/compare/v5.6.0...v5.7.0) (2026-07-07)


### Features

* **core:** Add concurrent hash map example and tests ([3e2a7c6](https://github.com/lrleon/Aleph-w/commit/3e2a7c64b6724a4cece37aa78002aafe7d542878))
* **core:** Add concurrent hash map example and tests ([7c16eee](https://github.com/lrleon/Aleph-w/commit/7c16eee86fddbadfda4df8151b13f4292881f0a6))
* **core:** Implement lock-free MPSC queue ([6ea8125](https://github.com/lrleon/Aleph-w/commit/6ea81251651067e6c9a8112b49fe166956890fe1))

## [5.6.0](https://github.com/lrleon/Aleph-w/compare/v5.5.0...v5.6.0) (2026-07-07)


### Features

* **mdspan:** Implement mdspan views and examples ([#75](https://github.com/lrleon/Aleph-w/issues/75)) ([cdaae30](https://github.com/lrleon/Aleph-w/commit/cdaae305267276421e1cf687f8fa782b5559c78b))

## [5.5.0](https://github.com/lrleon/Aleph-w/compare/v5.4.0...v5.5.0) (2026-07-05)


### Features

* **core:** Add coroutine generators ([#73](https://github.com/lrleon/Aleph-w/issues/73)) ([7965ec2](https://github.com/lrleon/Aleph-w/commit/7965ec2010609022adb724df676860d461b4a34f))

## [5.4.0](https://github.com/lrleon/Aleph-w/compare/v5.3.0...v5.4.0) (2026-07-03)


### Features

* **core:** Add flat_map, flat_set, ring_buffer, small_vector ([#71](https://github.com/lrleon/Aleph-w/issues/71)) ([4bf55e0](https://github.com/lrleon/Aleph-w/commit/4bf55e0dac7a0e4aef00edf691ea98337b42bb59))

## [5.3.0](https://github.com/lrleon/Aleph-w/compare/v5.2.0...v5.3.0) (2026-07-01)


### Features

* **core:** Add expected parsing for CA IO ([#68](https://github.com/lrleon/Aleph-w/issues/68)) ([9165f0c](https://github.com/lrleon/Aleph-w/commit/9165f0ccdd1b9170777ef42b668150e0fb2ea1d5))

## [5.2.0](https://github.com/lrleon/Aleph-w/compare/v5.1.0...v5.2.0) (2026-06-30)


### Features

* **cpp-compat:** add polyfill for std::expected with C++23 monadic ops ([#66](https://github.com/lrleon/Aleph-w/issues/66)) ([a11be29](https://github.com/lrleon/Aleph-w/commit/a11be292c5570be22e6db43e5750819093564925))

## [5.1.0](https://github.com/lrleon/Aleph-w/compare/v5.0.0...v5.1.0) (2026-06-29)


### Features

* Windows/MSVC and clang-cl port for Aleph-w ([#58](https://github.com/lrleon/Aleph-w/issues/58)) ([342b831](https://github.com/lrleon/Aleph-w/commit/342b831e6733ac80178fdb6677224858edf7cc84))
* Flat, versioned C ABI (`libalephca_c` / `ca-c-api.h`) exposing the cellular-automata engine to any language with a C FFI, plus a pure-C smoke test and experimental Rust bindings (`bindings/rust/`).
* Cellular-automata documentation: a six-chapter tutorial (`docs/tutorial/`), a performance tuning guide (`docs/performance.md`), and a reproducible 16-rule visual gallery (`docs/gallery/`) with a `docs-build` link-check workflow.
* Property-based tests and a libFuzzer harness (`Tests/fuzz/`) for the RLE/Life/CSV/checkpoint parsers.
* OSS compliance: `SECURITY.md`, `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md`, Dependabot, REUSE 3.x licensing with a `reuse-lint` gate, and a reproducible-build check.
* Coverage: Codecov upload and a per-module (`tpl_ca_*.H` vs `ca-*.H`) coverage breakdown.

### Security

* Checkpoint loader hardened against unbounded allocation (CWE-789 / CWE-190): `read_raw_payload` now bounds the declared `payload_size` against the actual file size and `inspect_checkpoint` validates `cell_count` against the extents. Surfaced by the new checkpoint fuzzer; regression tests added.

### Bug Fixes

* Relicensed 88 legacy `Examples/` files from GPL-3.0 to MIT so the repository is uniformly MIT.
* `Tarjan.H`: fixed two latent `_stack`/`stack_` typos that broke Debug builds instantiating `connected_components`/`test_connectivity`, and corrected the SCC documentation.

## [5.0.0](https://github.com/lrleon/Aleph-w/compare/v4.0.0...v5.0.0) (2026-06-20)


### ⚠ BREAKING CHANGES

* cellular automata framework, packaging and 4.0.0 release infrastructure ([#55](https://github.com/lrleon/Aleph-w/issues/55))

### Features

* **ah-stl-functional:** Implement reserve for stl_range and stl_linspace ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* **ah-stl-functional:** Implement reserve for stl_range and stl_linspace ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))
* **archeap:** Add move constructors and assignments ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* **archeap:** Add move constructors and assignments ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))
* cellular automata framework, packaging and 4.0.0 release infrastructure ([#55](https://github.com/lrleon/Aleph-w/issues/55)) ([730d5f3](https://github.com/lrleon/Aleph-w/commit/730d5f3b37238db2128eee979d0f238957a7830b))
* **driven_table:** Add `Event_Table<Signature>` for type safety ([4325d64](https://github.com/lrleon/Aleph-w/commit/4325d64c2139cdd0cfac823ff6c5443a372851c2))
* **driven_table:** Add `Event_Table<Signature>` for type safety ([f4d9347](https://github.com/lrleon/Aleph-w/commit/f4d93472b6422722403657ff31a3eefec71a0147))
* **driven_table:** Add `Event_Table<Signature>` for type safety ([1f177e5](https://github.com/lrleon/Aleph-w/commit/1f177e5da05e7ab5da858e7ee3fdce0dd5b62032))
* **driven_table:** Add `Event_Table<Signature>` for type safety ([9a6aec7](https://github.com/lrleon/Aleph-w/commit/9a6aec727cc61ad549dcb18933f216a081efd028))
* **driven_table:** Add move constructors and assignments for Static_Event_Table ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* **driven_table:** Add move constructors and assignments for Static_Event_Table ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))
* **functional:** Add sum, product, min, max, join, to_vector/dynlist methods ([6a169f9](https://github.com/lrleon/Aleph-w/commit/6a169f9f2e90701f1d192ed68e1498c62cedf13f))
* **functional:** Implement unique, intersperse, chunk, sliding, zip_with ([6a169f9](https://github.com/lrleon/Aleph-w/commit/6a169f9f2e90701f1d192ed68e1498c62cedf13f))
* **geometry:** Add Constrained Delaunay and Fortune's Voronoi algorithms ([91eb6fd](https://github.com/lrleon/Aleph-w/commit/91eb6fd6e39783c2c1d11f185d327003cd821f80))
* **graph:** Consolidate graph utilities and remove redundant files ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* **graph:** Consolidate graph utilities and remove redundant files ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))
* **linalg:** Add matrix_dims helper for modular_linalg.H ([6a169f9](https://github.com/lrleon/Aleph-w/commit/6a169f9f2e90701f1d192ed68e1498c62cedf13f))
* Migrate installation to INSTALL.md ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* Migrate installation to INSTALL.md ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))
* **protected_lhash, protected_odhash:** Disable copy/move for thread-safe hash tables ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* **protected_lhash, protected_odhash:** Disable copy/move for thread-safe hash tables ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))
* **quadtree:** Add move constructors and assignments ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* **quadtree:** Add move constructors and assignments ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))
* **ringfilecache:** Use strncpy for cache file name in RingFileCache ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* **ringfilecache:** Use strncpy for cache file name in RingFileCache ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))


### Bug Fixes

* **minhash:** Update iterator concept and constructor initialization ([6a169f9](https://github.com/lrleon/Aleph-w/commit/6a169f9f2e90701f1d192ed68e1498c62cedf13f))
* **parse_utils:** Catch `const std::out_of_range&` instead of `out_of_range` ([af612d6](https://github.com/lrleon/Aleph-w/commit/af612d6afa4a154dc9bbf2c12ed417a0435a9bbc))
* **parse_utils:** Catch `const std::out_of_range&` instead of `out_of_range` ([5c49df6](https://github.com/lrleon/Aleph-w/commit/5c49df6163abf9fa500b07207517962d57a8e5b8))
* **reservoir-sampling:** Correct overflow check in update ([6a169f9](https://github.com/lrleon/Aleph-w/commit/6a169f9f2e90701f1d192ed68e1498c62cedf13f))

## [Unreleased]

### Security
- **Checkpoint loader hardening (CWE-789 / CWE-190).** `load_checkpoint_into`
  could be driven into a multi-gigabyte allocation by a hostile or corrupt
  checkpoint header. `read_raw_payload` now bounds the declared `payload_size`
  against the actual file size, and `inspect_checkpoint` rejects headers whose
  `cell_count` is inconsistent with the declared extents or whose
  `cell_count * state_type_size` would overflow. Surfaced by the new
  checkpoint fuzzer (Phase 26); regression tests in
  `Tests/ca_checkpoint_safety_test.cc`.

### Added
- **Property-based tests** (`Tests/ca_properties_test.cc`): particle
  conservation for `BBM_Rule`/`TM_Gas_Rule`, Margolus reversibility,
  synchronous-engine determinism and `at_safe` well-definedness, each swept
  over many random grids.
- **Fuzzing harness** (`Tests/fuzz/`, Phase 26): libFuzzer targets for the
  RLE, Life 1.05/1.06, CSV and checkpoint parsers, with seed corpora and a
  weekly `fuzz` workflow.
- **OSS compliance** (Phase 30): `SECURITY.md`, `CODE_OF_CONDUCT.md`,
  `CONTRIBUTING.md`, Dependabot config, REUSE 3.x licensing (`REUSE.toml` +
  `LICENSES/`) with a `reuse-lint` job, and a reproducible-build check
  (`repro-build`).
- **Coverage** (Phase 27): Codecov upload, README coverage/REUSE badges and a
  per-module (`tpl_ca_*.H` vs `ca-*.H`) coverage breakdown in CI.
- **Documentation** (Phase 28): a six-chapter CA tutorial
  (`docs/tutorial/`), a performance tuning guide (`docs/performance.md`), and a
  reproducible visual gallery (`docs/gallery/`, 16 rendered rules) generated by
  `scripts/regen_gallery.sh` / `Examples/ca_gallery_gen.cc`, gated by a
  `docs-build` workflow with an internal link checker.
- **C ABI shim** (Phase 25): a flat, versioned C ABI (`ca-c-api.h`) built as the
  `libalephca_c` shared library, exposing the Game-of-Life engine to any
  language with a C FFI. Includes a pure-C smoke test (`Tests/c_abi_smoke.c`)
  and experimental Rust bindings (`bindings/rust/`: `aleph-ca-sys` + `aleph-ca`),
  gated by the `c-abi` workflow.

### Changed
- Relicensed 88 legacy `Examples/` files that still carried GPL-3.0 headers to
  MIT, making the repository uniformly MIT (the copyright holder's decision;
  resolves the contradiction with the root `LICENSE`).

## [4.0.0]

> Version note: this is the first release cut after `v3.1.1`. The cellular
> automata work was drafted internally under the milestone label "v2.0
> (industrial baseline)", but the public release line was already at 3.x,
> so the milestone ships as **4.0.0** to preserve SemVer ordering.

### Added
- Cellular-automata framework: lattices, neighborhoods, synchronous /
  asynchronous / parallel engines, Hashlife, multi-field SoA engines, and a
  broad set of rules (Game of Life, Wolfram, Gray-Scott, stochastic, block).
- Visualization and I/O sinks for CA: ASCII, SVG, PNG, GIF, NPY, VTK, TikZ,
  DOT, an HTML player, an X11 live viewer and an optional FFmpeg sink.
- Checkpointing with optional DEFLATE compression (vendored miniz backend).
- Weekly scientific reproductions (`reproductions/`) with quantitative gates.
- Performance-regression gate (`benchmarks/`) with six anchor benchmarks, a CI
  perf gate, baseline tracking and a 90-day trend page.
- Python bindings (`python/`) published as the `aleph-ca` wheel.
- **Packaging and distribution**:
  - CMake package config exporting the `Aleph::Aleph` and `Aleph::CA` imported
    targets via `find_package(Aleph 2.0 COMPONENTS CA REQUIRED)`.
  - CPack source/`.deb`/`.rpm` generators and a `release.yml` workflow on
    `v*` tags.
  - vcpkg port, Conan recipe and Spack package.
  - Canonical `VERSION` file and this changelog.

### Changed
- Project version bumped to `4.0.0`; CMake now reads it from the
  `VERSION.txt` file instead of hard-coding it.

### Deprecated
- `Event_Fct`, `Legacy_Static_Event_Table` and
  `Legacy_Dynamic_Event_Table` (`driven_table.H`): use the templated
  `Event_Table<Signature>` family with typed signatures. Removal no
  earlier than 5.0.0.
- `UseCondVar` (`useCondVar.H`): prefer `std::condition_variable` or
  `Aleph::bounded_channel<T>` from `concurrency_utils.H`. Removal no
  earlier than 5.0.0.
- Note: the `Exception_Prototypes` macro (`ahDefs.H`) remains
  documented as deprecated; dynamic exception specifications do not
  compile under the C++20 baseline, so the macro is unusable and will
  be removed in 5.0.0 (attributes cannot be attached to macros).

### Changed (BREAKING) — CA module migrated from `std::vector` to `Aleph::Array`

All public CA signatures that exposed `std::vector` now expose
`Aleph::Array` (phase 27.5.B). Exceptions are documented in
[`docs/std-vector-whitelist.md`](https://github.com/lrleon/Aleph-w/blob/master/docs/std-vector-whitelist.md).
Affected signatures:

- `ca-io.H`: `Binary_Cell_Pattern::comments` → `Array<std::string>`,
  `Binary_Cell_Pattern::alive` → `Array<Coord_Vec<2>>`,
  `Grid_Snapshot<T>::cells` → `Array<T>`, and
  `ca_io_detail::split_comment_lines` returns `Array<std::string>`.
- `ca-observer.H`: `Density_Observer::counts()/totals()`,
  `Activity_Observer::activity()`, `Entropy_Observer::entropy()`,
  `Sampling_Observer::snapshots()/step_indices()` return
  `const Array<…>&` instead of `const std::vector<…>&`.
- `ca-frame-stream.H`: `Directory_Frame_Sink::written_frames()` returns
  `const Array<std::pair<std::size_t, std::filesystem::path>>&`.
- `ca-metrics.H`: `state_histogram` returns `Array<ca_size_t>`.
- `tpl_ca_graph_automaton.H`: `Graph_Lattice` constructor takes
  `const Array<Array<std::size_t>>&`; `make_grid_graph_adjacency` and
  `make_path_graph_adjacency` return `Array<Array<std::size_t>>`.
- `ca-gif.H`: `ca_gif_detail::Frame::pixels` → `Array<RGB8>`;
  `write_gif` takes `const Array<ca_gif_detail::Frame>&`.

Migration guide (`std::vector` → `Aleph::Array`):

| `std::vector` idiom        | `Aleph::Array` equivalent                  |
|----------------------------|--------------------------------------------|
| `v.push_back(x)`           | `v.append(x)`                              |
| `v.emplace_back(a, b)`     | `v.append(T{a, b})`                        |
| `v.empty()`                | `v.is_empty()`                             |
| `v.data()`                 | `&v.base()` (guard with `is_empty()`)      |
| `v.erase(v.begin())`       | `(void) v.remove_first()`                  |
| `v.resize(n, x)`           | `while (v.size() < n) v.append(x);`        |
| `std::vector<T> v(n)`      | `Array<T> v(n, T{})` (`Array(n)` reserves capacity, it does NOT size) |
| `std::sort(v.begin(), v.end())` | `quicksort(&v.base(), 0, long(v.size()) - 1)` (`tpl_sort_utils.H`) |
| range-for, `v.size()`, `v[i]`, `v.reserve(n)`, `v.clear()` | unchanged |

## [3.1.1] — 2026-04-05

### Fixed
- Removed redundant namespace directives and consolidated error handling.

## [3.1.0] — 2026-03-05

### Added
- Four shortest-path algorithms: Bidirectional BFS, Dial, IDA* and 0-1 BFS.

### Fixed
- Geometry bug fixes; interval-tree improvements.

## [3.0.0] — 2026-01-27

### Added
- Large expansion of data structures and algorithms coverage, utility and
  infrastructure additions, and a significantly more complete test suite
  over the older `Genius` baseline.

### Changed
- License updated from GPLv3 to MIT.

## [Genius] — 2022-03-08

### Added
- Historical baseline: header-dominant C++ library of data structures and
  algorithms (sequences, trees, hash tables, graphs, geometry, numeric and
  compiler utilities) under `namespace Aleph`.

[Unreleased]: https://github.com/lrleon/Aleph-w/compare/v4.0.0...HEAD
[4.0.0]: https://github.com/lrleon/Aleph-w/compare/v3.1.1...v4.0.0
[3.1.1]: https://github.com/lrleon/Aleph-w/compare/v3.1.0...v3.1.1
[3.1.0]: https://github.com/lrleon/Aleph-w/compare/v3.0.0...v3.1.0
[3.0.0]: https://github.com/lrleon/Aleph-w/compare/Genius...v3.0.0
[Genius]: https://github.com/lrleon/Aleph-w/releases/tag/Genius1.0
