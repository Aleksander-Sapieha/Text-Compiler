build_textc:
	@mkdir -p build
	@gcc -c -o build/textc.o src/compile.c
	@gcc -o build/textc build/textc.o

install: build_textc
	@sudo install -m 755 build/textc /usr/local/bin/

clean:
	@rm -rf build