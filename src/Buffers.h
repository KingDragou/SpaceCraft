#include <glad/glad.h>
#include <vector>

#ifndef BUF_HEADER
#define BUF_HEADER

class VertexBuffer {
private:
	unsigned int buffer;
public:
	VertexBuffer(){
		glGenBuffers(1, &buffer);
	}
	~VertexBuffer() {
		glDeleteBuffers(1, &buffer);
	};

	void Bind() const {
		glBindBuffer(GL_ARRAY_BUFFER, buffer);
	}
	void Unbind() const {
		glBindBuffer(GL_ARRAY_BUFFER, 0);
	};

	void BufferData(unsigned int size, const void* data) const{
		if (data != nullptr) 
		{
			Bind();
			glBufferData(GL_ARRAY_BUFFER, size, data, GL_STATIC_DRAW);
		}

		
	}
	inline unsigned int get_buffer() { return buffer; }
};

class IndexBuffer {
private:
	
public:
	unsigned int m_Count;
	unsigned int buffer;

	IndexBuffer(unsigned int bytes, const unsigned int* data) : m_Count(bytes / sizeof(data[0])) {
		glGenBuffers(1, &buffer);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, bytes, data, GL_STATIC_DRAW);
	}
	IndexBuffer() {
		glGenBuffers(1, &buffer);
	}
	~IndexBuffer() {
		glDeleteBuffers(1, &buffer);
	}
	void BufferData(unsigned int size, const void* data) {
		Bind();
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, size, data, GL_STATIC_DRAW);
		m_Count = size / sizeof(unsigned int);
	}

	void Bind() const {
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
	}
	void Unbind() const {
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	}

	inline unsigned int get_buffer() { return buffer; }
	inline unsigned int get_count() const {return m_Count;}
};

class VertexArray {
	unsigned int vao;

public:
	VertexArray() {
		glGenVertexArrays(1, &vao);
	}

	~VertexArray(){}

	void Bind() const{
		glBindVertexArray(vao);
	}
	void init_vert_attrib(unsigned int index, int components, unsigned int stride, unsigned int position) {
		glEnableVertexAttribArray(index);
		glVertexAttribPointer(index, components, GL_FLOAT, false, stride * sizeof(float), (void*)(position*sizeof(float)));
	}
	void Unbind() const{}

	unsigned int get_vertex_array() { return vao; }
};

#endif