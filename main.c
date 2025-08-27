#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_OPCODES 50
#define MAX_LINES 200
#define MAX_SYMBOLS 100

typedef struct {
    char opcode[10];
    int format; // 指令格式 (1, 2, 3, 4)
    int code;   // 操作碼（16進位表示）
} sOpcode;

typedef struct {
    char loc[10];
    char label[50];
    char opcode[10];
    char operand[50];
    char objectCode[20];
} sLine;

typedef struct {
    char label[50];
    int address;
} sSymbol;

// 宣告時需寫出prefix: 0x，否則編譯器將視為十進位數字
sOpcode opcodeTable[MAX_OPCODES] = {
    {"STL", 3, 0x14}, {"STA", 3, 0x0C}, {"STX", 3, 0x10}, {"STCH", 3, 0x54},
    {"LDA", 3, 0x00}, {"LDB", 3, 0x69}, {"LDT", 3, 0x74}, {"LDCH", 3, 0x50},
    {"COMP", 3, 0x28}, {"JEQ", 3, 0x30}, {"J", 3, 0x3C}, {"JSUB", 3, 0x48},
    {"BYTE", 1, 0}, {"RESW", 3, 0}, {"RESB", 1, 0}, {"CLEAR", 2, 0xB4},
    {"TD", 3, 0xE0}, {"RD", 3, 0xD8}, {"COMPR", 2, 0xA0}, {"TIXR", 2, 0xB8},
    {"JLT", 3, 0x38}, {"RSUB", 3, 0x4C}, {"WD", 3, 0xDC}
};
int opcodeCount = 23;

sLine lines[MAX_LINES];
int lineCount = 0;
char *valid_opcodes[MAX_LINES];
int validLineCount = 0;

sSymbol symbolTable[MAX_SYMBOLS];
int symbolCount = 0;

int baseAddress = -1;

// 查找操作碼表
sOpcode *getOpcode( const char *word )
{
    for( int i = 0; i < opcodeCount; i++ )
    {
        if( strcmp(word, opcodeTable[i].opcode) == 0 )
        {
            return &opcodeTable[i];
        }
    }
    return NULL; // 非有效 OPCODE
}

// 查找符號表
int getSymbolAddress( const char *label )
{
    for( int i = 0; i < symbolCount; i++ )
    {
        if( strcmp(label, symbolTable[i].label) == 0 )
        {
            return symbolTable[i].address;
        }
    }
    return -1; // 未找到符號
}

void find_loc( FILE *pInputFile )
{
    char line[1000];
    int currentAddress = 0;

    while( fgets( line, sizeof(line), pInputFile ) )
    {
        char label[50] = "", opcode[50] = "", operand[50] = "";
        int numFields = sscanf( line, "%s %s %s", label, opcode, operand );

        sLine *currentLine = &lines[lineCount++];
        sprintf( currentLine->loc, "%04X", currentAddress );

        if( numFields == 3 )
        {
            strcpy( currentLine->label, label);
            strcpy( currentLine->opcode, opcode );
            strcpy( currentLine->operand, operand );
        }
        else if( numFields == 2 )
        {
            strcpy( currentLine->label, "" );
            strcpy( currentLine->opcode, label );
            strcpy( currentLine->operand, opcode );
        }
        else if( numFields == 1 )
        {
            strcpy( currentLine->label, "" );
            strcpy( currentLine->opcode, label );
            strcpy( currentLine->operand, "" );
        }

        if (strlen(currentLine->label) > 0)
        {
            strcpy( symbolTable[symbolCount].label, currentLine->label );
            symbolTable[symbolCount].address = currentAddress;
            symbolCount++;
        }

        sOpcode *op = getOpcode( currentLine->opcode );
        if(op || currentLine->opcode[0] == '+')
        {
            if ( strcmp( currentLine->opcode, "RESW" ) == 0 )
            {
                currentAddress += 3 * atoi( currentLine->operand );
            }
            else if ( strcmp(currentLine->opcode, "RESB" ) == 0 )
            {
                currentAddress += atoi( currentLine->operand );
            }
            else if ( strcmp( currentLine->opcode, "WORD" ) == 0 )
            {
                currentAddress += 3;
            }
            else if ( strcmp( currentLine->opcode, "BYTE" ) == 0 )
            {
                // 根據操作數 (operand) 的第一個字元決定如何計算當前地址的增量。
                // 如果第一個字元是 'X'，表示操作數是十六進制數字，則增量為操作數長度減去 3（排除 'X' 和括號）後除以 2。
                // 否則，增量為操作數長度減去 3（排除其他額外符號的部分）。
                currentAddress += (currentLine->operand[0] == 'X') ? (strlen(currentLine->operand) - 3) / 2 : strlen(currentLine->operand) - 3;
            }
            else
            {
                currentAddress += (currentLine->opcode[0] == '+') ? 4 : op->format;
            }
        }
    }
}

char *trim( char *str )
{
    char *end;
    while (isspace((unsigned char)*str)) str++; // 去掉開頭空白
    if (*str == 0) return str; // 全部是空白
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--; // 去掉尾部空白
    *(end + 1) = '\0'; // 添加終止符
    return str;
}

void generateObjectCode( sLine *line )
{
    sOpcode *op = getOpcode(line->opcode );
    if (!op && line->opcode[0] != '+') {
        strcpy( line->objectCode, "" ); // 非有效指令，無法生成 Object Code
        return;
    }
    
    if ( op && (strcmp(op->opcode, "RESW") == 0 || strcmp(op->opcode, "RESB") == 0 
        || strcmp(op->opcode, "BASE") == 0 || strcmp(op->opcode, "END") == 0 ) )
    {
        strcpy( line->objectCode, "" ); // 不生成 Object Code
        return;
    }

    // RSUB 不需要操作數
    if( op && strcmp(op->opcode, "RSUB") == 0 )
    {
        sprintf(line->objectCode, "%02X%04X", op->code | 3, 0 );
        return;
    }
    
    // 檢查 BYTE 的格式是否為 C' 或 X' 開頭
    if( line->operand[0] == 'C' && line->operand[1] == '\'' )
    {
        // 將 C'...' 內的內容轉換為 ASCII 碼
        const char *data = line->operand + 2; // 跳過 C'
        char *objectCodePtr = line->objectCode; // 指向 objectCode 的起始位址
        
        while( *data != '\'' && *data != '\0' )
        {
            // 將每個字符轉換為十六進制 ASCII 並存入 objectCode
            objectCodePtr += sprintf(objectCodePtr, "%02X", (unsigned char)*data );
            data++;
        }
    }
    else if( line->operand[0] == 'X' && line->operand[1] == '\'' )
    {
        // 檢查是否為 X'...' 格式並直接輸出十六進制
        const char *data = line->operand + 2; // 跳過 X'
        char *objectCodePtr = line->objectCode; // 指向 objectCode 的起始位址

        while( *data != '\'' && *data != '\0' )
        {
            // 直接將十六進制字元存入 objectCode
            *objectCodePtr++ = *data;
            data++;
        }
        *objectCodePtr = '\0'; // 確保 objectCode 以 '\0' 結尾
    }
    else if( op && op->format == 1 )
    {
        sprintf(line->objectCode, "%02X", op->code );
    }
    else if( op && op->format == 2 )
    {
        int r1 = 0, r2 = 0;
        char reg1[2] = {0}, reg2[2] = {0};
        
        // 分析操作數，假設格式為 "A,S" 或其他寄存器組合
        if( sscanf( line->operand, "%1[^,],%1s", reg1, reg2) == 2 )
        {
            // 處理第一個寄存器 r1
            if (strcmp(reg1, "A") == 0) r1 = 0;
            else if (strcmp(reg1, "X") == 0) r1 = 1;
            else if (strcmp(reg1, "L") == 0) r1 = 2;
            else if (strcmp(reg1, "B") == 0) r1 = 3;
            else if (strcmp(reg1, "S") == 0) r1 = 4;
            else if (strcmp(reg1, "T") == 0) r1 = 5;

            // 處理第二個寄存器 r2
            if (strcmp(reg2, "A") == 0) r2 = 0;
            else if (strcmp(reg2, "X") == 0) r2 = 1;
            else if (strcmp(reg2, "L") == 0) r2 = 2;
            else if (strcmp(reg2, "B") == 0) r2 = 3;
            else if (strcmp(reg2, "S") == 0) r2 = 4;
            else if (strcmp(reg2, "T") == 0) r2 = 5;
        }
        else if( sscanf(line->operand, "%1s", reg1) == 1 )
        {
            // 如果只有一個寄存器操作數，僅設定 r1，r2 預設為 0
            if (strcmp(reg1, "A") == 0) r1 = 0;
            else if (strcmp(reg1, "X") == 0) r1 = 1;
            else if (strcmp(reg1, "L") == 0) r1 = 2;
            else if (strcmp(reg1, "B") == 0) r1 = 3;
            else if (strcmp(reg1, "S") == 0) r1 = 4;
            else if (strcmp(reg1, "T") == 0) r1 = 5;
        }

        // 組合格式 2 的 Object Code
        sprintf( line->objectCode, "%02X%01X%01X", op->code, r1, r2 );
    }
    else if( op && op->format == 3 )
    {
        int n = 1, i = 1, x = 0, b = 0, p = 0, e = 0;
        int targetAddress = 0;
        
        if( line->operand[0] == '#' )
        {
            // 立即定址
            n = 0;
            i = 1;
            targetAddress = atoi(&line->operand[1] );
        }
        else if( line->operand[0] == '@' )
        {
            // 間接定址
            n = 1;
            i = 0;
            targetAddress = getSymbolAddress(&line->operand[1] );
        }
        else
        {
            // 簡單定址 (直接或 PC/基址相對)
            n = 1;
            i = 1;
            targetAddress = getSymbolAddress(line->operand );
        }

        if( targetAddress == -1 )
        {
            strcpy( line->objectCode, "ERROR" ); // 未找到目標位址
            return;
        }

        // 計算位移
        int pc = strtol(line->loc, NULL, 16) + 3;
        // 將十六進位格式的字串 line->loc 轉換為整數
        // strtol：
        // line->loc：要轉換的十六進位字串
        // NULL：不需要返回剩餘字串的位置
        // 16：指定基數為 16 (十六進位)
        // 加上偏移量 3，用於計算指令地址或記憶體偏移
        int displacement = targetAddress - pc;

        if( displacement >= -2048 && displacement <= 2047 )
        {
            p = 1; // 使用 PC 相對定址
        }
        else if( baseAddress != -1 && targetAddress - baseAddress >= 0 && targetAddress - baseAddress <= 4095 )
        {
            b = 1; // 使用基址相對定址
            displacement = targetAddress - baseAddress;
        }
        else
        {
            strcpy( line->objectCode, "ERROR" ); // 超出範圍
            return;
        }
        targetAddress = displacement & 0xFFF; // 保留 12 位

        // 組合 Object Code
        int opcode = op->code | (n << 1) | i;
        if( strcmp(op->opcode, "COMP") == 0 || strcmp(op->opcode, "RSUB") == 0 )
        {
            sprintf( line->objectCode, "%02X%04X", opcode, 0 );
        }
        else
        {
            // x 是第 3 位，向左移 3 位。
            // b 是第 2 位，向左移 2 位。
            // p 是第 1 位，向左移 1 位。
            // e 是第 0 位（最低位），保持不動。
            // 使用位元運算 | 將這些位合併成一個整數。
            // %02X：將 opcode 格式化為兩位 16 進位數字（不足 2 位會補 0）。
            // %01X：將位元組合後的值格式化為 1 位 16 進位數字。
            // %03X：將 targetAddress 格式化為 3 位 16 進位數字（不足 3 位會補 0）。
            sprintf( line->objectCode, "%02X%01X%03X", opcode, (x << 3) | (b << 2) | (p << 1) | e, targetAddress );
        }
    }
    else if( line->opcode[0] == '+' )
    {
        // 處理format 4 (4-byte 指令)
        int n = 1, i = 1, x = 0, b = 0, p = 0, e = 1; // e=1 表示format 4
        int targetAddress = 0;

        // 去掉 '+' 並查找對應的操作碼
        op = getOpcode( &line->opcode[1] );
        if( !op )
        {
            strcpy( line->objectCode, "ERROR" ); // 未找到對應操作碼
            return;
        }

        if( line->operand[0] == '#' )
        {
            // 立即定址
            n = 0;
            i = 1;
            targetAddress = atoi( &line->operand[1] );
        }
        else if( line->operand[0] == '@' )
        {
            // 間接定址
            n = 1;
            i = 0;
            targetAddress = getSymbolAddress( &line->operand[1] );
        }
        else
        {
            // 簡單定址 (直接位址)
            n = 1;
            i = 1;
            targetAddress = getSymbolAddress(line->operand );
        }

        if( targetAddress == -1 )
        {
            strcpy( line->objectCode, "ERROR" ); // 未找到目標位址
            return;
        }

        // 組合 Object Code
        int opcode = op->code | (n << 1) | i;
        sprintf( line->objectCode, "%02X%01X%05X", opcode, (x << 3) | (b << 2) | (p << 1) | e, targetAddress & 0xFFFFF );
    }

    if( line->objectCode[0] != '\0' && strcmp(line->objectCode, "ERROR") != 0 )
    {
        valid_opcodes[validLineCount] = line->objectCode;
        validLineCount++;
    }

}

void printResult()
{
    printf( "loc\t\tLABEL\t\tOPCODE\t\tOPERAND\t\tOBJECT CODE\n" );
    for( int i = 0; i < lineCount; i++ )
    {
        printf( "%s\t\t%s\t\t%s\t\t%s\t\t%s\n",lines[i].loc, lines[i].label, lines[i].opcode,
                   lines[i].operand, lines[i].objectCode );
    }
}

void create_object_program()
{
    FILE *pFile = fopen( "output.o", "w" );
    if( pFile == NULL )
    {
        perror( "Unable to open file" );
        return;
    }

    int length[validLineCount / 6 + 1];
    for( int i = 0; i <= validLineCount / 6; i++ )
    {
        length[i] = 0;
    }

    for( int i = 0; i < validLineCount; i++ )
    {
        length[i / 6] += strlen( valid_opcodes[i] );
    }

    for( int i = 0; i < lineCount; i++ )
    {
        if( strcmp( lines[i].opcode, "JSUB" ) == 0 || strcmp( lines[i].opcode, "+JSUB" ) == 0 )
        {
            length[validLineCount / 6] += strlen(lines[i].objectCode );
        }
    }

    int sum = 0;
    for( int i = 0; i <= validLineCount / 6; i++ )
    {
        sum += length[i];
    }

    fprintf( pFile, "H%s 000000^%06X\n", lines[0].label, sum / 2 );
    for( int i = 0; i < validLineCount; i++ )
    {
        if( i % 6 == 0 )
        {
            fprintf( pFile, "T^%06X^%02X^", i * 6, length[i / 6] / 2 );
        }
        fprintf( pFile, "%s", valid_opcodes[i] );
        if( (i + 1) % 6 == 0 || i == validLineCount - 1 )
        {
            fprintf(pFile, "\n" );
        }
        else
        {
            fprintf(pFile, "^" );
        }
    }

    for( int i = 0; i < lineCount; i++ )
    {
        if( strcmp( lines[i].opcode, "JSUB" ) == 0 || strcmp( lines[i].opcode, "+JSUB" ) == 0 )
        {
            fprintf( pFile, "M^00%04d^05\n", atoi( lines[i].loc ) + 1 );
        }
    }
    fprintf( pFile, "E^000000\n" );

    fclose( pFile );
}

int main()
{
    FILE *pInputFile;
    char inputfilename[256];
    char line[1000];
    int currentAddress = 0;

    printf( "Please enter the input file name: " );
    scanf( "%s", inputfilename );

    pInputFile = fopen( inputfilename, "r" );
    if( !pInputFile )
    {
        printf( "Error: Cannot open file '%s'\n", inputfilename );
        return 1;
    }

    find_loc( pInputFile );

    rewind( pInputFile );

    int currentLineIndex = 0;
    while( fgets( line, sizeof(line), pInputFile ) )
    {
        if( currentLineIndex >= lineCount )
        {
            break;
        }
        sLine *currentLine = &lines[currentLineIndex];
        generateObjectCode(currentLine);
        currentLineIndex++;
    }

    fclose( pInputFile );
    
    // printResult();

    create_object_program();

    return 0;
}
