// Path: compiler_project/code/symbol_table.c
//
// Hash table implementation for the Jive symbol table.
//
// STRATEGY: External chaining (separate chaining)
//   - table->symbols is an array of Symbol* (pointers to linked list heads)
//   - Each slot is the head of a singly-linked list of Symbol nodes
//   - Collisions are resolved by prepending to the linked list at the hashed slot
//   - Empty slot = NULL pointer (guaranteed by calloc zero-initialisation)
//
// Your tasks:
//   [ ] insert_symbol   -- hash the name, walk the chain, detect duplicates, prepend
//   [ ] lookup_symbol   -- hash the name, walk the chain, return &data or NULL
//   [ ] grow_table      -- allocate new array, rehash every existing node into it
//
// make_symbol_table, hash_string, string_equal, and free_symbol_table
// are already implemented for you -- read them carefully before starting.
//
// ---- Connection to last week -----------------------------------------------
//
//  Last week: generate_stack_machine_instructions walked the AST and emitted
//             SM_PUSH, SM_ADD, etc. for arithmetic expressions.
//
//  This week: when generate_stack_machine_instructions encounters a variable
//             declaration, it calls insert_symbol to record which stack slot
//             that variable lives in. When it encounters a variable reference,
//             it calls lookup_symbol to find that slot, then emits
//             SM_LOAD_LOCAL <slot> or SM_STORE_LOCAL <slot>.
//
//  generate_asm then translates those SM instructions to:
//             SM_LOAD_LOCAL  N  -->  mov rax, [rbp - 8*(N+1)]  ;  push rax
//             SM_STORE_LOCAL N  -->  pop rax  ;  mov [rbp - 8*(N+1)], rax
//


// ---- Symbol_Data ------------------------------------------------------------
//
// The VALUE associated with each name in the symbol table.
// When you call lookup_symbol and find a match, you get back a Symbol_Data*.

typedef struct Symbol_Data
{
	// Which local variable slot this symbol occupies in the stack frame.
	//
	// At runtime, slot N lives at memory address:  [rbp - 8 * (variable_slot + 1)]
	//
	//   slot 0  -->  [rbp -  8]
	//   slot 1  -->  [rbp - 16]
	//   slot 2  -->  [rbp - 24]
	//
	// generate_asm uses this field to emit the correct [rbp - N] offset.
	int variable_slot;

	// The static type of this variable (int, bool, etc.).
	// Used by the type-checker to catch type mismatches at compile time.
	Jive_Type type;

	// Where in the source file this variable was declared.
	// Stored so error messages can say "x was already declared at line 3".
	Loc loc;
} Symbol_Data;


// ---- Symbol -----------------------------------------------------------------
//
// One node in the linked list stored at a hash slot.
//
// Example: after inserting x (slot 2), y (slot 0), z (slot 2):
//
//   symbols[0]  -->  [y | data | next=NULL]
//   symbols[1]  -->  NULL
//   symbols[2]  -->  [z | data | next] --> [x | data | next=NULL]
//   symbols[3]  -->  NULL
//
// New symbols are PREPENDED to the front of the list (z was inserted after x,
// so z is at the front of the chain at slot 2).

typedef struct Symbol
{
	String      name;        // The variable name -- the key we hash and compare
	Symbol_Data data;        // The associated data (slot, type, location)
	struct Symbol *next;     // Next node in this slot's chain (NULL if last)
} Symbol;


// ---- Symbol_Table -----------------------------------------------------------
//
// The top-level hash table struct.

typedef struct Symbol_Table
{
	// Array of Symbol* -- one pointer per slot.
	// Each is the head of a linked list, or NULL if the slot is empty.
	// Allocated with calloc so all pointers start as NULL.
	Symbol **symbols;

	// Total number of slots in the symbols array.
	long number_of_slots;

	// Total number of symbols currently stored across all chains.
	// When entry_count >= number_of_slots * 0.7, grow_table is called
	// automatically inside insert_symbol to keep chains short.
	long entry_count;
} Symbol_Table;


// Forward declaration -- insert_symbol calls grow_table, which is defined below
void grow_table(Symbol_Table *table, long new_number_of_slots);

// ---- Helper functions for SM ------------------------------------------------

static int next_variable_slot = 0;
int get_next_variable_slot() { return next_variable_slot++; }
void reset_variable_slots()  { next_variable_slot = 0; }


// ---- make_symbol_table  [already implemented] -------------------------------
//
// Creates and returns an empty Symbol_Table with the given number of slots.
// Uses calloc so all Symbol* pointers are initialised to NULL.
//
// Example:
//   Symbol_Table st = make_symbol_table(32);

Symbol_Table make_symbol_table(long number_of_slots)
{
	Symbol_Table result = {
		.symbols         = calloc(number_of_slots, sizeof(Symbol *)),
		.number_of_slots = number_of_slots,
		.entry_count     = 0,
	};
	return result;
}


// ---- hash_string  [already implemented] -------------------------------------
//
// djb2 hash: maps a String to a non-negative unsigned long.
// Caller reduces to a slot index with:  hash_string(str) % number_of_slots
//
// Same string -> same hash value, always.
// Different strings -> usually different values, but collisions are possible
// (and normal -- that's what external chaining handles).

unsigned long hash_string(String str)
{
	unsigned long hash = 5381;
	for (long i = 0; i < str.count; i++)
	{
		hash = ((hash << 5) + hash) + (unsigned char)str.data[i];
	}
	return hash;
}


// ---- string_equal  [already implemented] ------------------------------------
//
// Returns true if both strings have the same length and the same characters.
// Used to compare keys while walking a chain.

bool string_equal(String a, String b)
{
	if (a.count != b.count) return false;
	return memcmp(a.data, b.data, a.count) == 0;
}

// ---- insert_symbol ----------------------------------------------------------
//
// Inserts a new symbol into the table.
// Returns false if a symbol with the same name already exists, true if 
// insertion succeeded.

bool insert_symbol(Symbol_Table *table, String name, Symbol_Data data)
{
	// Step 1: check load factor and grow if needed.
	if (table->entry_count >= table->number_of_slots * 0.7)
    {
        grow_table(table, table->number_of_slots * 2);
    }

	// Step 2: compute slot index.
	unsigned long hash = hash_string(name);
	long slot = hash % table->number_of_slots;

	// Step 3: walk the chain to check for duplicates.
	Symbol *current = table->symbols[slot];
	while (current != NULL)
	{
		if (string_equal(current->name, name))
		{
			return false; // Duplicate found.
		}
		current = current->next;
	}

	// Step 4: name not found, insert it.
	Symbol *new_symbol = malloc(sizeof(Symbol));
	new_symbol->name = name;
	new_symbol->data = data;

	// Step 5: prepend to the front of the list at this slot.
	new_symbol->next     = table->symbols[slot];
	table->symbols[slot] = new_symbol;
	table->entry_count++;

	// Step 6: return true.
	return true;
}

// ---- lookup_symbol ----------------------------------------------------------
//
// Looks up a symbol by name and returns a pointer to its Symbol_Data.
// Returns NULL if no symbol with that name exists.

Symbol_Data *lookup_symbol(Symbol_Table *table, String name)
{
	// Step 1: compute the slot index.
	long slot = hash_string(name) % table->number_of_slots;

	// Step 2: walk the chain at table->symbols[slot].
	Symbol *current = table->symbols[slot];
	while (current != NULL)
	{
		// Step 3: check for a match.
		if (string_equal(current->name, name))
		{
			return &current->data; // Match found, return pointer to data.
		}
		current = current->next; // Move to the next node in the chain.
	}

	// Step 4: no match found, return NULL.
	return NULL;
}

// ---- grow_table -------------------------------------------------------------
//
// Grows the symbol table to new_number_of_slots.
// All existing Symbol nodes are MOVED (not copied) into the new array.

void grow_table(Symbol_Table *table, long new_number_of_slots)
{
	// Step 1: Allocate the new slot array.
	Symbol **new_symbols = calloc(new_number_of_slots, sizeof(Symbol *));

	// Step 2: Loop i from 0 to table->number_of_slots - 1.
	for (long i = 0; i < table->number_of_slots; i++)
	{
		Symbol *current = table->symbols[i];
		while (current != NULL)
		{
			// Step 2a: Save next.
			Symbol *next = current->next;

			// Step 2b: Compute new slot.
			unsigned long hash = hash_string(current->name);
			long new_slot = hash % new_number_of_slots;

			// Step 2c: Prepend node into new array.
			current->next = new_symbols[new_slot];
			new_symbols[new_slot] = current;

			// Step 2d: Advance.
			current = next;
		}
	}

	// Step 3: Free the OLD array (NOT the nodes -- they are being reused).
	free(table->symbols);
	
	// Step 4: Update the table fields.
	table->symbols = new_symbols;
	table->number_of_slots = new_number_of_slots;
}


// ---- free_symbol_table  [already implemented] -------------------------------
//
// Frees every Symbol node in every chain, then frees the symbols array.
// Call when the scope this table represents goes out of use.

void free_symbol_table(Symbol_Table *table)
{
	for (long i = 0; i < table->number_of_slots; i++)
	{
		Symbol *current = table->symbols[i];
		while (current != NULL)
		{
			Symbol *next = current->next;
			free(current);
			current = next;
		}
	}
	free(table->symbols);
}