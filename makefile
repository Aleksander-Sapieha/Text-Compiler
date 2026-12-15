build_textc:
	@mkdir -p build
	@gcc -o build/textc src/compile.c

install: build_textc
	@sudo install -m 755 build/textc /usr/local/bin/

clean:
	@rm -rf build